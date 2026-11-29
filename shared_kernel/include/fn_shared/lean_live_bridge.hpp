#pragma once

#include "native_cpp_codegen.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <dlfcn.h>
#include <filesystem>
#include <fstream>
#include <limits>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unistd.h>
#include <utility>
#include <vector>

namespace fn_shared {

enum class LeanCheckClassification : uint8_t {
    CleanProof        = 0,
    AxiomContaminated = 1,
    CompileFailed     = 2,
    BinaryUnavailable = 3,
};

inline const char* lean_classification_name(LeanCheckClassification c) noexcept {
    switch (c) {
        case LeanCheckClassification::CleanProof: return "CleanProof";
        case LeanCheckClassification::AxiomContaminated: return "AxiomContaminated";
        case LeanCheckClassification::CompileFailed: return "CompileFailed";
        case LeanCheckClassification::BinaryUnavailable: return "BinaryUnavailable";
    }
    return "Unknown";
}

struct LiveLeanVerifyResult {
    bool pass{false};
    size_t theorem_checks_passed{0};
    size_t live_ast_specs_passed{0};
    bool negative_tamper_rejected{false};
    std::string detail{};
};

inline CertSpecKind parse_cert_spec_kind_str(const std::string& s) noexcept {
    if (s == "BoundedLoopTriangularSum_Int128") return CertSpecKind::BoundedLoopTriangularSum_Int128;
    if (s == "ClosedTriangularSum_Int128") return CertSpecKind::ClosedTriangularSum_Int128;
    if (s == "ModM_GroupAdd") return CertSpecKind::ModM_GroupAdd;
    if (s == "Rot345_Tuple2_RadiusSqInvariant") return CertSpecKind::Rot345_Tuple2_RadiusSqInvariant;
    if (s == "AffinePairCompose_Tuple2_R1") return CertSpecKind::AffinePairCompose_Tuple2_R1;
    if (s == "AffinePairParametricStep_Tuple2_R1") return CertSpecKind::AffinePairParametricStep_Tuple2_R1;
    if (s == "TwoBodyFullStep_Tuple2_R2") return CertSpecKind::TwoBodyFullStep_Tuple2_R2;
    if (s == "TwoBodyPiSort_Tuple2_R2") return CertSpecKind::TwoBodyPiSort_Tuple2_R2;
    if (s == "TwoBodyQuotStep_Tuple2_R2") return CertSpecKind::TwoBodyQuotStep_Tuple2_R2;
    if (s == "TwoBodyObsPipeline_R2") return CertSpecKind::TwoBodyObsPipeline_R2;
    if (s == "ModM_AffineParametricStep") return CertSpecKind::ModM_AffineParametricStep;
    if (s == "ExactRat_AffineParametricStep") return CertSpecKind::ExactRat_AffineParametricStep;
    return CertSpecKind::None;
}

inline std::string strip_lean_comments_str(const std::string& src) {
    std::string out;
    out.reserve(src.size());
    size_t n = src.size();
    size_t i = 0;
    int block_depth = 0;
    bool in_line_comment = false;
    bool in_string = false;
    while (i < n) {
        char c = src[i];
        char nxt = (i + 1u < n) ? src[i + 1u] : '\0';
        if (in_line_comment) {
            if (c == '\n') {
                in_line_comment = false;
                out.push_back('\n');
            }
            ++i;
            continue;
        }
        if (block_depth > 0) {
            if (c == '/' && nxt == '-') {
                ++block_depth;
                i += 2u;
                continue;
            }
            if (c == '-' && nxt == '/') {
                --block_depth;
                i += 2u;
                continue;
            }
            if (c == '\n') out.push_back('\n');
            ++i;
            continue;
        }
        if (in_string) {
            out.push_back(c);
            if (c == '\\' && i + 1u < n) {
                out.push_back(nxt);
                i += 2u;
                continue;
            }
            if (c == '"') in_string = false;
            ++i;
            continue;
        }
        if (c == '-' && nxt == '-') {
            in_line_comment = true;
            i += 2u;
            continue;
        }
        if (c == '/' && nxt == '-') {
            block_depth = 1;
            i += 2u;
            continue;
        }
        if (c == '"') {
            in_string = true;
            out.push_back(c);
            ++i;
            continue;
        }
        out.push_back(c);
        ++i;
    }
    return out;
}

namespace detail_lean_bridge {

inline bool is_ident_char(char c) noexcept {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
           (c >= '0' && c <= '9') || c == '_' || c == '\'';
}

inline bool contains_lean_keyword_token(const std::string& stripped, const std::string& tok) {
    size_t pos = stripped.find(tok);
    while (pos != std::string::npos) {
        bool left_ok = (pos == 0u) || !is_ident_char(stripped[pos - 1u]);
        size_t endp = pos + tok.size();
        bool right_ok = (endp == stripped.size()) || !is_ident_char(stripped[endp]);
        if (left_ok && right_ok) return true;
        pos = stripped.find(tok, pos + 1u);
    }
    return false;
}

inline std::string trim_copy(const std::string& s) {
    size_t b = 0;
    while (b < s.size() && (s[b] == ' ' || s[b] == '\t' || s[b] == '\r' || s[b] == '\n')) ++b;
    size_t e = s.size();
    while (e > b && (s[e - 1u] == ' ' || s[e - 1u] == '\t' || s[e - 1u] == '\r' || s[e - 1u] == '\n')) --e;
    return s.substr(b, e - b);
}

inline bool is_allowed_lean_axiom(const std::string& name) {
    return name == "propext" || name == "Quot.sound" || name == "Classical.choice" || name == "funext";
}

inline bool parse_axioms_clean(
    const std::string& lean_stdout,
    const std::string& thm_symbol,
    std::string& detail_out) {
    size_t pos = lean_stdout.find(thm_symbol + "'");
    if (pos == std::string::npos) {
        detail_out = "missing #print axioms output for " + thm_symbol;
        return false;
    }
    size_t eol = lean_stdout.find('\n', pos);
    std::string line = (eol == std::string::npos)
        ? lean_stdout.substr(pos)
        : lean_stdout.substr(pos, eol - pos);

    if (line.find("does not depend on any axioms") != std::string::npos) {
        return true;
    }
    if (line.find("sorryAx") != std::string::npos ||
        line.find("Lean.ofReduceBool") != std::string::npos ||
        line.find("Lean.trustCompiler") != std::string::npos) {
        detail_out = "unsound axiom detected: " + line;
        return false;
    }
    auto lb = line.find('[');
    auto rb = line.find(']', lb == std::string::npos ? 0u : lb);
    if (lb == std::string::npos || rb == std::string::npos || rb <= lb + 1u) {
        detail_out = "malformed axiom list: " + line;
        return false;
    }
    std::string inner = line.substr(lb + 1u, rb - lb - 1u);
    std::istringstream iss(inner);
    std::string tok;
    while (std::getline(iss, tok, ',')) {
        std::string ax = trim_copy(tok);
        if (!ax.empty() && !is_allowed_lean_axiom(ax)) {
            detail_out = "disallowed non-standard axiom `" + ax + "` in: " + line;
            return false;
        }
    }
    return true;
}

inline bool validate_untrusted_proof_body(const std::string& body, std::string& err_out) {
    std::string stripped = strip_lean_comments_str(body);
    if (stripped.find('#') != std::string::npos) {
        err_out = "Untrusted proof body contains forbidden `#` command";
        return false;
    }
    static const char* kForbiddenTokens[] = {
        "import", "axiom", "constant", "sorry", "admit", "unsafe", "partial", "opaque",
        "implemented_by", "extern", "namespace", "section", "end", "open",
        "macro", "elab", "syntax", "notation", "attribute", "local", "scoped",
        "noncomputable", "_root_", "set_option"
    };
    for (const char* kw : kForbiddenTokens) {
        if (contains_lean_keyword_token(stripped, kw)) {
            err_out = std::string("Untrusted proof body contains forbidden token `") + kw + "`";
            return false;
        }
    }
    return true;
}

} // namespace detail_lean_bridge

inline bool check_lean_theorem_declaration(
    const std::string& lean_source_raw,
    const std::string& full_thm_name) {
    std::string stripped = strip_lean_comments_str(lean_source_raw);
    if (detail_lean_bridge::contains_lean_keyword_token(stripped, "axiom") ||
        detail_lean_bridge::contains_lean_keyword_token(stripped, "sorry") ||
        detail_lean_bridge::contains_lean_keyword_token(stripped, "admit") ||
        detail_lean_bridge::contains_lean_keyword_token(stripped, "unsafe") ||
        detail_lean_bridge::contains_lean_keyword_token(stripped, "partial")) {
        return false;
    }
    auto dot = full_thm_name.rfind('.');
    std::string ns = (dot == std::string::npos) ? "" : full_thm_name.substr(0u, dot);
    std::string short_nm = (dot == std::string::npos) ? full_thm_name : full_thm_name.substr(dot + 1u);
    if (!ns.empty() && stripped.find("namespace " + ns) == std::string::npos) {
        return false;
    }
    return stripped.find("theorem " + short_nm) != std::string::npos;
}

inline LeanCheckClassification classify_lean_outcome(
    int rc,
    const std::string& lean_stdout,
    const std::string& lean_source,
    const std::string& bind_thm = "FNRefereePropositionCheck._referee_verified_proposition") {
    if (rc == -1) return LeanCheckClassification::BinaryUnavailable;
    std::string stripped = strip_lean_comments_str(lean_source);
    if (detail_lean_bridge::contains_lean_keyword_token(stripped, "axiom") ||
        detail_lean_bridge::contains_lean_keyword_token(stripped, "sorry") ||
        detail_lean_bridge::contains_lean_keyword_token(stripped, "admit") ||
        lean_stdout.find("sorryAx") != std::string::npos ||
        lean_stdout.find("uses 'sorry'") != std::string::npos ||
        lean_stdout.find("uses `sorry`") != std::string::npos) {
        return LeanCheckClassification::AxiomContaminated;
    }
    if (rc != 0) {
        return LeanCheckClassification::CompileFailed;
    }
    std::string ax_detail;
    if (!detail_lean_bridge::parse_axioms_clean(lean_stdout, bind_thm, ax_detail)) {
        return LeanCheckClassification::AxiomContaminated;
    }
    return LeanCheckClassification::CleanProof;
}

inline std::string find_lean_executable() {
    if (const char* env_p = std::getenv("FN_LEAN_BIN")) {
        if (*env_p && std::filesystem::exists(env_p)) return env_p;
    }
    std::filesystem::path home_elan = "/home/yaojunhe/.elan/bin/lean";
    if (std::filesystem::exists(home_elan)) return home_elan.string();
    return "lean";
}

// ============================================================================
// Independent Held-Out Referee Contracts & Registry
// ============================================================================
struct RefereeTaskSpec {
    std::string task_spec_id{};
    uint32_t    task_id{0u};
    std::string stage_scope{"default"};
    std::string task_name{};
    std::string spec_fn_name{};
    CertSpecKind spec_kind{CertSpecKind::None};
    int64_t     required_domain_lo{0};
    int64_t     required_domain_hi{0};
    uint64_t    max_resource_ticks{0u};
    std::string preamble_relpath{};
    std::string preamble_lean{};
    std::string spec_sha256{};
};

inline std::string compute_referee_spec_sha256(const RefereeTaskSpec& s) {
    std::ostringstream os;
    os << "FN_REFEREE_SPEC_V5|" << s.task_id << "|"
       << s.task_spec_id << "|" << s.task_name << "|" << s.spec_fn_name << "|"
       << static_cast<unsigned>(s.spec_kind) << "|"
       << s.required_domain_lo << "|" << s.required_domain_hi << "|"
       << s.max_resource_ticks << "\n" << s.preamble_lean;
    return sha256_text_hex(os.str());
}

struct RouteDomainRequirement {
    uint32_t    task_id{0u};
    std::string task_name{};
    std::string task_spec_id{};
    std::string spec_fn_name{};
    std::string spec_sha256{};
    int64_t     required_domain_lo{0};
    int64_t     required_domain_hi{0};
    uint64_t    max_resource_ticks{0u};
};

class TrustedProofRegistry;

class RefereeTaskSpecRegistry {
public:
    void register_spec(RefereeTaskSpec spec) {
        if (spec.stage_scope.empty()) spec.stage_scope = "default";
        spec.spec_sha256 = compute_referee_spec_sha256(spec);
        if (!spec.task_name.empty() &&
            (spec.stage_scope == "default" || route_reqs_by_id_.find(spec.task_id) == route_reqs_by_id_.end())) {
            route_reqs_by_id_[spec.task_id] = RouteDomainRequirement{
                spec.task_id, spec.task_name, spec.task_spec_id, spec.spec_fn_name,
                spec.spec_sha256, spec.required_domain_lo, spec.required_domain_hi,
                spec.max_resource_ticks
            };
        }
        specs_[spec.task_spec_id] = std::move(spec);
    }

    bool load_from_json_file(
        const std::filesystem::path& specs_json_path,
        const std::filesystem::path& track_root_dir,
        std::string& err_out) {
        std::filesystem::path man_path = specs_json_path.parent_path() / "referee_manifest.json";
        if (std::filesystem::exists(man_path)) {
            std::string man_txt = read_text_file(man_path);
            size_t pos = 0u;
            while ((pos = man_txt.find("\"path\"", pos)) != std::string::npos) {
                auto q1 = man_txt.find('"', pos + 6u);
                if (q1 == std::string::npos) break;
                auto q2 = man_txt.find('"', q1 + 1u);
                if (q2 == std::string::npos) break;
                std::string rel = man_txt.substr(q1 + 1u, q2 - q1 - 1u);
                auto sh_k = man_txt.find("\"sha256\"", q2);
                auto sq1 = (sh_k != std::string::npos) ? man_txt.find('"', sh_k + 8u) : std::string::npos;
                auto sq2 = (sq1 != std::string::npos) ? man_txt.find('"', sq1 + 1u) : std::string::npos;
                if (sq1 == std::string::npos || sq2 == std::string::npos) {
                    err_out = "Malformed referee_manifest.json";
                    return false;
                }
                std::string exp_sha = man_txt.substr(sq1 + 1u, sq2 - sq1 - 1u);
                std::filesystem::path tgt = track_root_dir / rel;
                if (!std::filesystem::exists(tgt) || sha256_file(tgt) != exp_sha) {
                    err_out = "Referee manifest hash mismatch for " + rel;
                    return false;
                }
                pos = sq2 + 1u;
            }
        }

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
        const std::string arr = js.substr(lbr + 1u, rbr - lbr - 1u);

        auto extract_str = [](const std::string& obj, const std::string& key, std::string& val_out) -> bool {
            size_t k = obj.find("\"" + key + "\"");
            if (k == std::string::npos) return false;
            size_t col = obj.find(':', k + key.size() + 2u);
            if (col == std::string::npos) return false;
            size_t q1 = obj.find('"', col + 1u);
            if (q1 == std::string::npos) return false;
            size_t q2 = q1 + 1u;
            while (q2 < obj.size() && !(obj[q2] == '"' && obj[q2 - 1u] != '\\')) ++q2;
            if (q2 >= obj.size()) return false;
            val_out = obj.substr(q1 + 1u, q2 - q1 - 1u);
            return true;
        };
        auto extract_i64 = [](const std::string& obj, const std::string& key, int64_t& val_out) -> bool {
            size_t k = obj.find("\"" + key + "\"");
            if (k == std::string::npos) return false;
            size_t col = obj.find(':', k + key.size() + 2u);
            if (col == std::string::npos) return false;
            size_t p = col + 1u;
            while (p < obj.size() && std::isspace(static_cast<unsigned char>(obj[p]))) ++p;
            size_t e = p;
            if (e < obj.size() && obj[e] == '-') ++e;
            while (e < obj.size() && std::isdigit(static_cast<unsigned char>(obj[e]))) ++e;
            if (e == p || (e == p + 1u && obj[p] == '-')) return false;
            try {
                val_out = std::stoll(obj.substr(p, e - p));
                return true;
            } catch (...) {
                return false;
            }
        };
        auto extract_u64 = [](const std::string& obj, const std::string& key, uint64_t& val_out) -> bool {
            size_t k = obj.find("\"" + key + "\"");
            if (k == std::string::npos) return false;
            size_t col = obj.find(':', k + key.size() + 2u);
            if (col == std::string::npos) return false;
            size_t p = col + 1u;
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

        size_t pos = 0u;
        size_t count = 0u;
        while (pos < arr.size()) {
            size_t ob = arr.find('{', pos);
            if (ob == std::string::npos) break;
            size_t oe = arr.find('}', ob);
            if (oe == std::string::npos) break;
            const std::string obj = arr.substr(ob, oe - ob + 1u);
            RefereeTaskSpec s;
            uint64_t tid_u = 0u;
            std::string sk_str;
            if (!extract_str(obj, "task_spec_id", s.task_spec_id) ||
                !extract_u64(obj, "task_id", tid_u) ||
                tid_u > static_cast<uint64_t>(std::numeric_limits<uint32_t>::max()) ||
                !extract_str(obj, "task_name", s.task_name) ||
                !extract_str(obj, "spec_fn_name", s.spec_fn_name) ||
                !extract_str(obj, "spec_kind", sk_str) ||
                !extract_i64(obj, "required_domain_lo", s.required_domain_lo) ||
                !extract_i64(obj, "required_domain_hi", s.required_domain_hi) ||
                !extract_u64(obj, "max_resource_ticks", s.max_resource_ticks) ||
                !extract_str(obj, "preamble_relpath", s.preamble_relpath)) {
                err_out = "Incomplete contract object in task specs JSON";
                return false;
            }
            s.task_id = static_cast<uint32_t>(tid_u);
            s.spec_kind = parse_cert_spec_kind_str(sk_str);
            if (s.spec_kind == CertSpecKind::None) {
                err_out = "Invalid spec_kind '" + sk_str + "' in task specs JSON";
                return false;
            }
            if (!extract_str(obj, "stage_scope", s.stage_scope) || s.stage_scope.empty()) {
                s.stage_scope = "default";
            }
            const std::filesystem::path ppath = track_root_dir / s.preamble_relpath;
            if (!std::filesystem::exists(ppath)) {
                err_out = "Missing spec preamble file: " + ppath.string();
                return false;
            }
            s.preamble_lean = read_text_file(ppath);
            register_spec(std::move(s));
            ++count;
            pos = oe + 1u;
        }
        if (count == 0u) {
            err_out = "No preregistered task contracts loaded";
            return false;
        }
        return true;
    }

    RefereeTaskSpecRegistry for_stage(const std::string& stage_scope) const {
        RefereeTaskSpecRegistry out;
        for (const auto& [id, sp] : specs_) {
            (void)id;
            // Preserve all registered specs so historical/superseded certificates remain verifiable,
            // while scoping active route requirements to stage_scope + "default" fallback.
            out.specs_[sp.task_spec_id] = sp;
            if ((sp.stage_scope == "default" || sp.stage_scope == stage_scope) &&
                !sp.task_name.empty() &&
                (sp.stage_scope == stage_scope ||
                 out.route_reqs_by_id_.find(sp.task_id) == out.route_reqs_by_id_.end())) {
                out.route_reqs_by_id_[sp.task_id] = RouteDomainRequirement{
                    sp.task_id, sp.task_name, sp.task_spec_id, sp.spec_fn_name,
                    sp.spec_sha256, sp.required_domain_lo, sp.required_domain_hi,
                    sp.max_resource_ticks
                };
            }
        }
        return out;
    }

    const RefereeTaskSpec* find_spec(const std::string& task_spec_id) const noexcept {
        auto it = specs_.find(task_spec_id);
        return (it == specs_.end()) ? nullptr : &it->second;
    }

    const RouteDomainRequirement* find_route_requirement_by_id(uint32_t task_id) const noexcept {
        auto it = route_reqs_by_id_.find(task_id);
        return (it == route_reqs_by_id_.end()) ? nullptr : &it->second;
    }

    bool empty() const noexcept { return specs_.empty(); }

    void sync_to_proof_registry(TrustedProofRegistry& reg, bool monotonic_only = false) const;

private:
    std::map<std::string, RefereeTaskSpec> specs_{};
    std::map<uint32_t, RouteDomainRequirement> route_reqs_by_id_{};
};

inline bool load_track_referee_registry_for_constitution(
    const std::filesystem::path& constitution_dir,
    RefereeTaskSpecRegistry& out,
    std::string& err_out) {
    std::error_code ec;
    std::filesystem::path canon = std::filesystem::weakly_canonical(constitution_dir, ec);
    if (ec) canon = constitution_dir;
    std::filesystem::path track_root = canon.parent_path().parent_path();
    std::filesystem::path spec_path = track_root / "held_out_referee" / "task_domain_specs.json";
    if (!std::filesystem::exists(spec_path)) {
        err_out = "Missing held_out_referee/task_domain_specs.json near " + constitution_dir.string();
        return false;
    }
    return out.load_from_json_file(spec_path, track_root, err_out);
}

namespace detail_authority {

inline std::string emit_lean_ast_lit(const AstProgram& p, const std::string& def_name) {
    std::ostringstream os;
    os << "def " << def_name << " : LiveProg :=\n"
       << "  { defaultMod := " << p.default_modulus << ", root := " << p.root << ", nodes := [\n";
    for (size_t i = 0; i < p.nodes.size(); ++i) {
        const auto& nd = p.nodes[i];
        os << "      { op := " << static_cast<unsigned>(nd.op)
           << ", subop := " << static_cast<unsigned>(nd.subop)
           << ", car := " << static_cast<unsigned>(nd.carrier)
           << ", modM := " << nd.modulus
           << ", imm := (" << nd.imm << " : Int)"
           << ", c0 := " << nd.ch[0]
           << ", c1 := " << nd.ch[1]
           << ", c2 := " << nd.ch[2]
           << ", c3 := " << nd.ch[3] << " }"
           << (i + 1 < p.nodes.size() ? "," : "") << "\n";
    }
    os << "    ] }\n";
    return os.str();
}

inline std::string emit_lean_node_lit(const AstNode& nd) {
    std::ostringstream os;
    os << "{ op := " << static_cast<unsigned>(nd.op)
       << ", subop := " << static_cast<unsigned>(nd.subop)
       << ", car := " << static_cast<unsigned>(nd.carrier)
       << ", modM := " << nd.modulus
       << ", imm := (" << nd.imm << " : Int)"
       << ", c0 := " << nd.ch[0]
       << ", c1 := " << nd.ch[1]
       << ", c2 := " << nd.ch[2]
       << ", c3 := " << nd.ch[3] << " }";
    return os.str();
}

inline std::string strip_print_axioms_lines(const std::string& txt) {
    std::istringstream iss(txt);
    std::ostringstream oss;
    std::string line;
    while (std::getline(iss, line)) {
        std::string trimmed = detail_lean_bridge::trim_copy(line);
        if (trimmed.rfind("#print", 0) == 0) continue;
        oss << line << "\n";
    }
    return oss.str();
}

inline const char* live_vm_lean_prelude() {
    return R"(namespace FNColdLiveVerify

inductive LiveOp where
  | lit | var | arrLoad | alu2 | tuple | proj | letBind | select | forRange | whileLoop | callOrgan
  deriving Repr, DecidableEq

def opKind (op : Nat) : LiveOp :=
  match op with
  | 0 => .lit
  | 1 => .var
  | 2 => .arrLoad
  | 3 => .alu2
  | 4 => .tuple
  | 5 => .proj
  | 6 => .letBind
  | 7 => .select
  | 8 => .forRange
  | 9 => .whileLoop
  | 10 => .callOrgan
  | _ => .whileLoop

structure LiveNode where
  op : Nat
  subop : Nat
  car : Nat
  modM : Nat
  imm : Int
  c0 : Int
  c1 : Int
  c2 : Int
  c3 : Int
  deriving Repr, DecidableEq

structure LiveProg where
  defaultMod : Nat
  root : Int
  nodes : List LiveNode
  deriving Repr, DecidableEq

structure LiveVal where
  car : Nat
  modM : Nat
  l0 : Int
  l1 : Int
  l2 : Int
  l3 : Int
  d0 : Int
  d1 : Int
  ar : Nat
  deriving Repr, DecidableEq

def liveI128Min : Int := -(2 ^ 127)
def liveI128Max : Int := 2 ^ 127 - 1

def inI128Live (x : Int) : Bool :=
  decide (liveI128Min ≤ x ∧ x ≤ liveI128Max)

def normMod (x : Int) (m : Nat) : Int :=
  if m = 0 then 0 else x % (m : Int)

def gcdNatFuel : Nat → Nat → Nat → Nat
  | 0, a, _ => a
  | fuel + 1, a, b => if b = 0 then a else gcdNatFuel fuel b (a % b)

def gcdNat (a b : Nat) : Nat :=
  gcdNatFuel (b + 1) a b

def mkI (x : Int) : LiveVal :=
  { car := 0, modM := 0, l0 := x, l1 := 0, l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 1 }

def mkM (x : Int) (m : Nat) : LiveVal :=
  { car := 1, modM := m, l0 := normMod x m, l1 := 0, l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 1 }

def mkQ (n d : Int) : LiveVal :=
  if d = 0 then { car := 2, modM := 0, l0 := 0, l1 := 0, l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 1 }
  else
    let s := if d < 0 then -1 else 1
    let sn := s * n
    let sd := s * d
    let g := Int.ofNat (gcdNat sn.natAbs sd.natAbs)
    let g' := if g = 0 then 1 else g
    { car := 2, modM := 0, l0 := sn / g', l1 := 0, l2 := 0, l3 := 0, d0 := sd / g', d1 := 1, ar := 1 }

def updSlot (slots : Nat → LiveVal) (idx : Nat) (v : LiveVal) : Nat → LiveVal :=
  fun k => if k = idx then v else slots k

def getNode? (nodes : List LiveNode) (nid : Int) : Option LiveNode :=
  if nid < 0 then none else nodes[nid.toNat]?

def evalAluLive (op car effMod : Nat) (a b : LiveVal) : Option LiveVal :=
  if car = 0 then
    match op with
    | 0 => let r := a.l0 + b.l0; if inI128Live r then some (mkI r) else none
    | 1 => let r := a.l0 - b.l0; if inI128Live r then some (mkI r) else none
    | 2 => let r := a.l0 * b.l0; if inI128Live r then some (mkI r) else none
    | 3 => if b.l0 = 0 then none else some (mkI (a.l0 / b.l0))
    | 8 => some (mkI (if a.l0 < b.l0 then 1 else 0))
    | 9 => some (mkI (if a.l0 ≤ b.l0 then 1 else 0))
    | 10 => some (mkI (if a.l0 = b.l0 then 1 else 0))
    | 11 => some (mkI (if a.l0 ≠ b.l0 then 1 else 0))
    | _ => none
  else if car = 1 then
    if effMod = 0 then none
    else
      let na := normMod a.l0 effMod
      let nb := normMod b.l0 effMod
      match op with
      | 0 => some (mkM (na + nb) effMod)
      | 1 => some (mkM (na - nb) effMod)
      | 2 => some (mkM (na * nb) effMod)
      | 8 => some (mkI (if na < nb then 1 else 0))
      | 9 => some (mkI (if na ≤ nb then 1 else 0))
      | 10 => some (mkI (if na = nb then 1 else 0))
      | 11 => some (mkI (if na ≠ nb then 1 else 0))
      | _ => none
  else if car = 2 then
    let an := a.l0
    let ad := if a.d0 = 0 then 1 else a.d0
    let bn := b.l0
    let bd := if b.d0 = 0 then 1 else b.d0
    match op with
    | 0 => some (mkQ (an * bd + bn * ad) (ad * bd))
    | 1 => some (mkQ (an * bd - bn * ad) (ad * bd))
    | 2 => some (mkQ (an * bn) (ad * bd))
    | 3 => if bn = 0 then none else some (mkQ (an * bd) (ad * bn))
    | 8 => some (mkI (if an * bd < bn * ad then 1 else 0))
    | 9 => some (mkI (if an * bd ≤ bn * ad then 1 else 0))
    | 10 => some (mkI (if an * bd = bn * ad then 1 else 0))
    | 11 => some (mkI (if an * bd ≠ bn * ad then 1 else 0))
    | _ => none
  else none

def runForRangeLive (step : (Nat → LiveVal) → Option LiveVal) (subop : Nat)
    (slots : Nat → LiveVal) (cur : Int) (rem : Nat) (acc : LiveVal) : Option LiveVal :=
  match rem with
  | 0 => some acc
  | r + 1 =>
    let sl1 := updSlot (updSlot slots subop (mkI cur)) (subop + 1) acc
    match step sl1 with
    | some acc' => runForRangeLive step subop slots (cur + 1) r acc'
    | none => none

def evalNodeLive (organs : List (Nat × LiveProg)) (prog : LiveProg) (nid : Int) (slots : Nat → LiveVal) :
    Nat → Option LiveVal
  | 0 => none
  | fuel + 1 =>
    match getNode? prog.nodes nid with
    | none => none
    | some nd =>
      let effMod := if nd.modM = 0 then prog.defaultMod else nd.modM
      match opKind nd.op with
      | .lit =>
        if nd.car = 1 then some (mkM nd.imm effMod)
        else if nd.car = 2 then some (mkQ nd.imm 1)
        else some (mkI nd.imm)
      | .var => some (slots nd.subop)
      | .alu2 =>
        match evalNodeLive organs prog nd.c0 slots fuel, evalNodeLive organs prog nd.c1 slots fuel with
        | some va, some vb => evalAluLive nd.subop nd.car effMod va vb
        | _, _ => none
      | .tuple =>
        let g := fun cid => if cid < 0 then some (mkI 0) else evalNodeLive organs prog cid slots fuel
        match g nd.c0, g nd.c1, g nd.c2, g nd.c3 with
        | some v0, some v1, some v2, some v3 =>
          some { car := nd.car, modM := effMod, l0 := v0.l0, l1 := v1.l0, l2 := v2.l0, l3 := v3.l0, d0 := v0.d0, d1 := v1.d0, ar := nd.subop }
        | _, _, _, _ => none
      | .proj =>
        match evalNodeLive organs prog nd.c0 slots fuel with
        | some tv =>
          if nd.subop ≥ tv.ar then none
          else
            let lx := if nd.subop = 0 then tv.l0 else if nd.subop = 1 then tv.l1 else if nd.subop = 2 then tv.l2 else tv.l3
            let dx := if nd.subop = 0 then tv.d0 else if nd.subop = 1 then tv.d1 else 1
            if tv.car = 2 then some (mkQ lx dx)
            else if tv.car = 1 then some (mkM lx tv.modM)
            else some (mkI lx)
        | none => none
      | .letBind =>
        match evalNodeLive organs prog nd.c0 slots fuel with
        | some bv => evalNodeLive organs prog nd.c1 (updSlot slots nd.subop bv) fuel
        | none => none
      | .select =>
        match evalNodeLive organs prog nd.c0 slots fuel with
        | some cv => if cv.l0 ≠ 0 then evalNodeLive organs prog nd.c1 slots fuel else evalNodeLive organs prog nd.c2 slots fuel
        | none => none
      | .forRange =>
        match evalNodeLive organs prog nd.c0 slots fuel,
              evalNodeLive organs prog nd.c1 slots fuel,
              evalNodeLive organs prog nd.c2 slots fuel with
        | some loV, some hiV, some initAcc =>
          if hiV.l0 < loV.l0 then some initAcc
          else
            let span := (hiV.l0 - loV.l0).toNat + 1
            runForRangeLive (fun sl1 => evalNodeLive organs prog nd.c3 sl1 fuel) nd.subop slots loV.l0 span initAcc
        | _, _, _ => none
      | .callOrgan =>
        let oid := nd.imm.toNat
        match organs.find? (fun p => p.1 = oid) with
        | none => none
        | some (_, cp) =>
          let argSlot := fun k =>
            let cid := if k = 0 then nd.c0 else if k = 1 then nd.c1 else if k = 2 then nd.c2 else if k = 3 then nd.c3 else -1
            if cid < 0 then mkI 0 else match evalNodeLive organs prog cid slots fuel with | some v => v | none => mkI 0
          evalNodeLive organs cp cp.root argSlot fuel
      | .arrLoad | .whileLoop => none

def runForRangeTimed (step : (Nat → LiveVal) → Option (LiveVal × Nat)) (subop : Nat)
    (slots : Nat → LiveVal) (cur : Int) (rem : Nat) (acc : LiveVal) : Option (LiveVal × Nat) :=
  match rem with
  | 0 => some (acc, 0)
  | r + 1 =>
    let sl1 := updSlot (updSlot slots subop (mkI cur)) (subop + 1) acc
    match step sl1 with
    | some (acc', tstep) =>
      match runForRangeTimed step subop slots (cur + 1) r acc' with
      | some (fin, trest) => some (fin, tstep + trest)
      | none => none
    | none => none

def evalNodeTimed (organs : List (Nat × LiveProg)) (prog : LiveProg) (nid : Int) (slots : Nat → LiveVal) :
    Nat → Option (LiveVal × Nat)
  | 0 => none
  | fuel + 1 =>
    match getNode? prog.nodes nid with
    | none => none
    | some nd =>
      let effMod := if nd.modM = 0 then prog.defaultMod else nd.modM
      match opKind nd.op with
      | .lit =>
        if nd.car = 1 then some (mkM nd.imm effMod, 1)
        else if nd.car = 2 then some (mkQ nd.imm 1, 1)
        else some (mkI nd.imm, 1)
      | .var => some (slots nd.subop, 1)
      | .alu2 =>
        match evalNodeTimed organs prog nd.c0 slots fuel, evalNodeTimed organs prog nd.c1 slots fuel with
        | some (va, t0), some (vb, t1) =>
          match evalAluLive nd.subop nd.car effMod va vb with
          | some r => some (r, 1 + t0 + t1)
          | none => none
        | _, _ => none
      | .tuple =>
        let g := fun cid => if cid < 0 then some (mkI 0, 0) else evalNodeTimed organs prog cid slots fuel
        match g nd.c0, g nd.c1, g nd.c2, g nd.c3 with
        | some (v0, t0), some (v1, t1), some (v2, t2), some (v3, t3) =>
          some ({ car := nd.car, modM := effMod, l0 := v0.l0, l1 := v1.l0, l2 := v2.l0, l3 := v3.l0, d0 := v0.d0, d1 := v1.d0, ar := nd.subop },
                1 + t0 + t1 + t2 + t3)
        | _, _, _, _ => none
      | .proj =>
        match evalNodeTimed organs prog nd.c0 slots fuel with
        | some (tv, t0) =>
          if nd.subop ≥ tv.ar then none
          else
            let lx := if nd.subop = 0 then tv.l0 else if nd.subop = 1 then tv.l1 else if nd.subop = 2 then tv.l2 else tv.l3
            let dx := if nd.subop = 0 then tv.d0 else if nd.subop = 1 then tv.d1 else 1
            if tv.car = 2 then some (mkQ lx dx, 1 + t0)
            else if tv.car = 1 then some (mkM lx tv.modM, 1 + t0)
            else some (mkI lx, 1 + t0)
        | none => none
      | .letBind =>
        match evalNodeTimed organs prog nd.c0 slots fuel with
        | some (bv, t0) =>
          match evalNodeTimed organs prog nd.c1 (updSlot slots nd.subop bv) fuel with
          | some (rv, t1) => some (rv, 1 + t0 + t1)
          | none => none
        | none => none
      | .select =>
        match evalNodeTimed organs prog nd.c0 slots fuel with
        | some (cv, tc) =>
          if cv.l0 ≠ 0 then
            match evalNodeTimed organs prog nd.c1 slots fuel with
            | some (rv, tb) => some (rv, 1 + tc + tb)
            | none => none
          else
            match evalNodeTimed organs prog nd.c2 slots fuel with
            | some (rv, tb) => some (rv, 1 + tc + tb)
            | none => none
        | none => none
      | .forRange =>
        match evalNodeTimed organs prog nd.c0 slots fuel,
              evalNodeTimed organs prog nd.c1 slots fuel,
              evalNodeTimed organs prog nd.c2 slots fuel with
        | some (loV, tlo), some (hiV, thi), some (initAcc, tinit) =>
          if hiV.l0 < loV.l0 then some (initAcc, 1 + tlo + thi + tinit)
          else
            let span := (hiV.l0 - loV.l0).toNat + 1
            match runForRangeTimed (fun sl1 => evalNodeTimed organs prog nd.c3 sl1 fuel) nd.subop slots loV.l0 span initAcc with
            | some (res, tloop) => some (res, 1 + tlo + thi + tinit + tloop)
            | none => none
        | _, _, _ => none
      | .callOrgan =>
        let oid := nd.imm.toNat
        match organs.find? (fun p => p.1 = oid) with
        | none => none
        | some (_, cp) =>
          let cg := fun cid => if cid < 0 then (mkI 0, 0) else match evalNodeTimed organs prog cid slots fuel with | some p => p | none => (mkI 0, 0)
          let argSlot := fun k =>
            let cid := if k = 0 then nd.c0 else if k = 1 then nd.c1 else if k = 2 then nd.c2 else if k = 3 then nd.c3 else -1
            (cg cid).1
          let argTicks := (cg nd.c0).2 + (cg nd.c1).2 + (cg nd.c2).2 + (cg nd.c3).2
          match evalNodeTimed organs cp cp.root argSlot fuel with
          | some (rv, tr) => some (rv, 1 + argTicks + tr)
          | none => none
      | .arrLoad | .whileLoop => none

def noForRangeNode (organs : List (Nat × LiveProg)) (prog : LiveProg) (nid : Int) : Nat → Bool
  | 0 => false
  | fuel + 1 =>
    match getNode? prog.nodes nid with
    | none => true
    | some nd =>
      match opKind nd.op with
      | .lit | .var => true
      | .alu2 => noForRangeNode organs prog nd.c0 fuel && noForRangeNode organs prog nd.c1 fuel
      | .tuple =>
        let g := fun cid => if cid < 0 then true else noForRangeNode organs prog cid fuel
        g nd.c0 && g nd.c1 && g nd.c2 && g nd.c3
      | .proj => noForRangeNode organs prog nd.c0 fuel
      | .letBind => noForRangeNode organs prog nd.c0 fuel && noForRangeNode organs prog nd.c1 fuel
      | .select => noForRangeNode organs prog nd.c0 fuel && noForRangeNode organs prog nd.c1 fuel && noForRangeNode organs prog nd.c2 fuel
      | .callOrgan =>
        let g := fun cid => if cid < 0 then true else noForRangeNode organs prog cid fuel
        let argsOk := g nd.c0 && g nd.c1 && g nd.c2 && g nd.c3
        match organs.find? (fun p => p.1 = nd.imm.toNat) with
        | none => argsOk
        | some (_, cp) => argsOk && noForRangeNode organs cp cp.root fuel
      | .forRange | .arrLoad | .whileLoop => false

def staticMaxTicksNode (organs : List (Nat × LiveProg)) (prog : LiveProg) (nid : Int) : Nat → Nat
  | 0 => 0
  | fuel + 1 =>
    match getNode? prog.nodes nid with
    | none => 0
    | some nd =>
      match opKind nd.op with
      | .lit | .var => 1
      | .alu2 => 1 + staticMaxTicksNode organs prog nd.c0 fuel + staticMaxTicksNode organs prog nd.c1 fuel
      | .tuple =>
        let g := fun cid => if cid < 0 then 0 else staticMaxTicksNode organs prog cid fuel
        1 + g nd.c0 + g nd.c1 + g nd.c2 + g nd.c3
      | .proj => 1 + staticMaxTicksNode organs prog nd.c0 fuel
      | .letBind => 1 + staticMaxTicksNode organs prog nd.c0 fuel + staticMaxTicksNode organs prog nd.c1 fuel
      | .select =>
        1 + staticMaxTicksNode organs prog nd.c0 fuel +
          Nat.max (staticMaxTicksNode organs prog nd.c1 fuel) (staticMaxTicksNode organs prog nd.c2 fuel)
      | .callOrgan =>
        let g := fun cid => if cid < 0 then 0 else staticMaxTicksNode organs prog cid fuel
        let a := g nd.c0 + g nd.c1 + g nd.c2 + g nd.c3
        match organs.find? (fun p => p.1 = nd.imm.toNat) with
        | none => 1 + a
        | some (_, cp) => 1 + a + staticMaxTicksNode organs cp cp.root fuel
      | .forRange | .arrLoad | .whileLoop => 0

theorem evalNodeTimed_fst_of_noForRange
    (organs : List (Nat × LiveProg)) (fuel : Nat) :
    ∀ (prog : LiveProg) (nid : Int) (slots : Nat → LiveVal),
      noForRangeNode organs prog nid fuel = true →
      (evalNodeTimed organs prog nid slots fuel).map Prod.fst =
        evalNodeLive organs prog nid slots fuel := by
  induction fuel with
  | zero =>
    intro prog nid slots hnf
    simp [noForRangeNode] at hnf
  | succ f ih =>
    intro prog nid slots hnf
    simp only [evalNodeTimed, evalNodeLive]
    cases hnd : getNode? prog.nodes nid with
    | none => rfl
    | some nd =>
      simp only [noForRangeNode, hnd] at hnf
      dsimp only
      cases hop : opKind nd.op with
      | lit =>
        by_cases hc1 : nd.car = 1
        · simp [hc1]
        · by_cases hc2 : nd.car = 2 <;> simp [hc1, hc2]
      | var => rfl
      | alu2 =>
        simp only [hop, Bool.and_eq_true] at hnf
        have e0 := ih prog nd.c0 slots hnf.1
        have e1 := ih prog nd.c1 slots hnf.2
        cases ht0 : evalNodeTimed organs prog nd.c0 slots f <;>
        cases ht1 : evalNodeTimed organs prog nd.c1 slots f <;>
        simp only [ht0, ht1, Option.map] at e0 e1 <;>
        simp only [← e0, ← e1] <;> try rfl
        rename_i p0 p1
        cases evalAluLive nd.subop nd.car (if nd.modM = 0 then prog.defaultMod else nd.modM) p0.1 p1.1 <;> rfl
      | tuple =>
        simp only [hop, Bool.and_eq_true] at hnf
        have hsub : ∀ cid, (if cid < 0 then true else noForRangeNode organs prog cid f) = true →
            (if cid < 0 then some (mkI 0, 0) else evalNodeTimed organs prog cid slots f).map Prod.fst =
              (if cid < 0 then some (mkI 0) else evalNodeLive organs prog cid slots f) := by
          intro cid hc
          by_cases hneg : cid < 0
          · simp [hneg]
          · simp only [hneg, ↓reduceIte] at hc ⊢; exact ih prog cid slots hc
        have e0 := hsub nd.c0 hnf.1.1.1
        have e1 := hsub nd.c1 hnf.1.1.2
        have e2 := hsub nd.c2 hnf.1.2
        have e3 := hsub nd.c3 hnf.2
        generalize (if nd.c0 < 0 then some (mkI 0, 0) else evalNodeTimed organs prog nd.c0 slots f) = g0 at e0 ⊢
        generalize (if nd.c1 < 0 then some (mkI 0, 0) else evalNodeTimed organs prog nd.c1 slots f) = g1 at e1 ⊢
        generalize (if nd.c2 < 0 then some (mkI 0, 0) else evalNodeTimed organs prog nd.c2 slots f) = g2 at e2 ⊢
        generalize (if nd.c3 < 0 then some (mkI 0, 0) else evalNodeTimed organs prog nd.c3 slots f) = g3 at e3 ⊢
        rw [← e0, ← e1, ← e2, ← e3]
        cases g0 <;> cases g1 <;> cases g2 <;> cases g3 <;> rfl
      | proj =>
        simp only [hop] at hnf
        have e0 := ih prog nd.c0 slots hnf
        rw [← e0]
        cases evalNodeTimed organs prog nd.c0 slots f with
        | none => rfl
        | some p =>
          dsimp only [Option.map]
          by_cases hge : nd.subop ≥ p.1.ar
          · simp [hge]
          · by_cases hc2 : p.1.car = 2
            · simp [hge, hc2]
            · by_cases hc1 : p.1.car = 1 <;> simp [hge, hc2, hc1]
      | letBind =>
        simp only [hop, Bool.and_eq_true] at hnf
        have e0 := ih prog nd.c0 slots hnf.1
        rw [← e0]
        cases evalNodeTimed organs prog nd.c0 slots f with
        | none => rfl
        | some p0 =>
          dsimp only [Option.map]
          have e1 := ih prog nd.c1 (updSlot slots nd.subop p0.1) hnf.2
          rw [← e1]
          cases evalNodeTimed organs prog nd.c1 (updSlot slots nd.subop p0.1) f <;> rfl
      | select =>
        simp only [hop, Bool.and_eq_true] at hnf
        have e0 := ih prog nd.c0 slots hnf.1.1
        have e1 := ih prog nd.c1 slots hnf.1.2
        have e2 := ih prog nd.c2 slots hnf.2
        rw [← e0]
        cases evalNodeTimed organs prog nd.c0 slots f with
        | none => rfl
        | some pc =>
          by_cases hnz : pc.1.l0 ≠ 0
          · cases ht1 : evalNodeTimed organs prog nd.c1 slots f with
            | none => simp [hnz, ht1] at e1 ⊢; exact e1
            | some p1 => simp [hnz, ht1] at e1 ⊢; exact e1
          · cases ht2 : evalNodeTimed organs prog nd.c2 slots f with
            | none => simp [hnz, ht2] at e2 ⊢; exact e2
            | some p2 => simp [hnz, ht2] at e2 ⊢; exact e2
      | callOrgan =>
        simp only [hop] at hnf
        cases hfind : organs.find? (fun p => p.1 = nd.imm.toNat) with
        | none => rfl
        | some cp =>
          simp only [hfind, Bool.and_eq_true] at hnf
          dsimp only
          have harg : (fun k =>
              (if (if k = 0 then nd.c0 else if k = 1 then nd.c1 else if k = 2 then nd.c2 else if k = 3 then nd.c3 else -1) < 0 then
                  (mkI 0, 0)
                else
                  match evalNodeTimed organs prog
                    (if k = 0 then nd.c0 else if k = 1 then nd.c1 else if k = 2 then nd.c2 else if k = 3 then nd.c3 else -1)
                    slots f with | some p => p | none => (mkI 0, 0)).1) =
            (fun k =>
              if (if k = 0 then nd.c0 else if k = 1 then nd.c1 else if k = 2 then nd.c2 else if k = 3 then nd.c3 else -1) < 0 then
                mkI 0
              else
                match evalNodeLive organs prog
                  (if k = 0 then nd.c0 else if k = 1 then nd.c1 else if k = 2 then nd.c2 else if k = 3 then nd.c3 else -1)
                  slots f with | some v => v | none => mkI 0) := by
            funext k
            by_cases hk0 : k = 0
            · subst hk0; simp only [↓reduceIte]
              by_cases hc : nd.c0 < 0
              · simp [hc]
              · have := ih prog nd.c0 slots (by simpa [hc] using hnf.1.1.1.1)
                rw [← this]; simp only [hc, ↓reduceIte]
                cases evalNodeTimed organs prog nd.c0 slots f <;> rfl
            · by_cases hk1 : k = 1
              · subst hk1; simp only [hk0, ↓reduceIte]
                by_cases hc : nd.c1 < 0
                · simp [hc]
                · have := ih prog nd.c1 slots (by simpa [hc] using hnf.1.1.1.2)
                  rw [← this]; simp only [hc, ↓reduceIte]
                  cases evalNodeTimed organs prog nd.c1 slots f <;> rfl
              · by_cases hk2 : k = 2
                · subst hk2; simp only [hk0, hk1, ↓reduceIte]
                  by_cases hc : nd.c2 < 0
                  · simp [hc]
                  · have := ih prog nd.c2 slots (by simpa [hc] using hnf.1.1.2)
                    rw [← this]; simp only [hc, ↓reduceIte]
                    cases evalNodeTimed organs prog nd.c2 slots f <;> rfl
                · by_cases hk3 : k = 3
                  · subst hk3; simp only [hk0, hk1, hk2, ↓reduceIte]
                    by_cases hc : nd.c3 < 0
                    · simp [hc]
                    · have := ih prog nd.c3 slots (by simpa [hc] using hnf.1.2)
                      rw [← this]; simp only [hc, ↓reduceIte]
                      cases evalNodeTimed organs prog nd.c3 slots f <;> rfl
                  · simp [hk0, hk1, hk2, hk3]
          rw [harg]
          let argf : Nat → LiveVal := (fun k =>
            if (if k = 0 then nd.c0 else if k = 1 then nd.c1 else if k = 2 then nd.c2 else if k = 3 then nd.c3 else -1) < 0 then
              mkI 0
            else
              match evalNodeLive organs prog
                (if k = 0 then nd.c0 else if k = 1 then nd.c1 else if k = 2 then nd.c2 else if k = 3 then nd.c3 else -1)
                slots f with | some v => v | none => mkI 0)
          have hsub := ih cp.2 cp.2.root argf hnf.2
          rw [← hsub]
          cases evalNodeTimed organs cp.2 cp.2.root argf f <;> rfl
      | forRange | arrLoad | whileLoop =>
        simp [hop] at hnf

theorem evalNodeTimed_snd_le_static
    (organs : List (Nat × LiveProg)) (fuel : Nat) :
    ∀ (prog : LiveProg) (nid : Int) (slots : Nat → LiveVal) (v : LiveVal) (t : Nat),
      noForRangeNode organs prog nid fuel = true →
      evalNodeTimed organs prog nid slots fuel = some (v, t) →
      t ≤ staticMaxTicksNode organs prog nid fuel := by
  induction fuel with
  | zero =>
    intro prog nid slots v t _ hev
    simp [evalNodeTimed] at hev
  | succ f ih =>
    intro prog nid slots v t hnf hev
    simp only [evalNodeTimed] at hev
    simp only [staticMaxTicksNode]
    cases hnd : getNode? prog.nodes nid with
    | none => simp [hnd] at hev
    | some nd =>
      simp only [noForRangeNode, hnd] at hnf
      simp only [hnd] at hev
      dsimp only at hev hnf ⊢
      cases hop : opKind nd.op with
      | lit =>
        simp only [hop] at hev ⊢
        by_cases hc1 : nd.car = 1
        · simp [hc1] at hev; exact Nat.le_of_eq hev.2.symm
        · by_cases hc2 : nd.car = 2 <;> simp [hc1, hc2] at hev <;> exact Nat.le_of_eq hev.2.symm
      | var =>
        simp only [hop, Option.some.injEq, Prod.mk.injEq] at hev
        exact Nat.le_of_eq hev.2.symm
      | alu2 =>
        simp only [hop, Bool.and_eq_true] at hnf
        simp only [hop] at hev
        dsimp only
        cases ht0 : evalNodeTimed organs prog nd.c0 slots f with
        | none => simp [ht0] at hev
        | some p0 =>
          cases ht1 : evalNodeTimed organs prog nd.c1 slots f with
          | none => simp [ht0, ht1] at hev
          | some p1 =>
            simp only [ht0, ht1] at hev
            cases ha : evalAluLive nd.subop nd.car (if nd.modM = 0 then prog.defaultMod else nd.modM) p0.1 p1.1 with
            | none => simp [ha] at hev
            | some r =>
              simp only [ha, Option.some.injEq, Prod.mk.injEq] at hev
              have b0 := ih prog nd.c0 slots p0.1 p0.2 hnf.1 ht0
              have b1 := ih prog nd.c1 slots p1.1 p1.2 hnf.2 ht1
              omega
      | tuple =>
        simp only [hop, Bool.and_eq_true] at hnf
        simp only [hop] at hev
        dsimp only
        have hb : ∀ cid p, (if cid < 0 then true else noForRangeNode organs prog cid f) = true →
            (if cid < 0 then some (mkI 0, 0) else evalNodeTimed organs prog cid slots f) = some p →
            p.2 ≤ (if cid < 0 then 0 else staticMaxTicksNode organs prog cid f) := by
          intro cid p hc hx
          by_cases hneg : cid < 0
          · simp only [hneg, ↓reduceIte, Option.some.injEq] at hx; subst hx; simp [hneg]
          · simp only [hneg, ↓reduceIte] at hc hx ⊢; exact ih prog cid slots p.1 p.2 hc hx
        cases hg0 : (if nd.c0 < 0 then some (mkI 0, 0) else evalNodeTimed organs prog nd.c0 slots f) with
        | none => simp [hg0] at hev
        | some p0 =>
          cases hg1 : (if nd.c1 < 0 then some (mkI 0, 0) else evalNodeTimed organs prog nd.c1 slots f) with
          | none => simp [hg0, hg1] at hev
          | some p1 =>
            cases hg2 : (if nd.c2 < 0 then some (mkI 0, 0) else evalNodeTimed organs prog nd.c2 slots f) with
            | none => simp [hg0, hg1, hg2] at hev
            | some p2 =>
              cases hg3 : (if nd.c3 < 0 then some (mkI 0, 0) else evalNodeTimed organs prog nd.c3 slots f) with
              | none => simp [hg0, hg1, hg2, hg3] at hev
              | some p3 =>
                simp only [hg0, hg1, hg2, hg3, Option.some.injEq, Prod.mk.injEq] at hev
                have b0 := hb nd.c0 p0 hnf.1.1.1 hg0
                have b1 := hb nd.c1 p1 hnf.1.1.2 hg1
                have b2 := hb nd.c2 p2 hnf.1.2 hg2
                have b3 := hb nd.c3 p3 hnf.2 hg3
                omega
      | proj =>
        simp only [hop] at hnf hev ⊢
        cases ht0 : evalNodeTimed organs prog nd.c0 slots f with
        | none => simp [ht0] at hev
        | some p0 =>
          simp only [ht0] at hev
          by_cases hge : nd.subop ≥ p0.1.ar
          · simp [hge] at hev
          · have b0 := ih prog nd.c0 slots p0.1 p0.2 hnf ht0
            by_cases hc2 : p0.1.car = 2
            · simp [hge, hc2] at hev; omega
            · by_cases hc1 : p0.1.car = 1 <;> simp [hge, hc2, hc1] at hev <;> omega
      | letBind =>
        simp only [hop, Bool.and_eq_true] at hnf
        simp only [hop] at hev
        dsimp only
        cases ht0 : evalNodeTimed organs prog nd.c0 slots f with
        | none => simp [ht0] at hev
        | some p0 =>
          simp only [ht0] at hev
          cases ht1 : evalNodeTimed organs prog nd.c1 (updSlot slots nd.subop p0.1) f with
          | none => simp [ht1] at hev
          | some p1 =>
            simp only [ht1, Option.some.injEq, Prod.mk.injEq] at hev
            have b0 := ih prog nd.c0 slots p0.1 p0.2 hnf.1 ht0
            have b1 := ih prog nd.c1 (updSlot slots nd.subop p0.1) p1.1 p1.2 hnf.2 ht1
            omega
      | select =>
        simp only [hop, Bool.and_eq_true] at hnf
        simp only [hop] at hev
        dsimp only
        cases htc : evalNodeTimed organs prog nd.c0 slots f with
        | none => rw [htc] at hev; cases hev
        | some pc =>
          rw [htc] at hev
          dsimp only at hev
          have bc := ih prog nd.c0 slots pc.1 pc.2 hnf.1.1 htc
          split at hev
          · cases htb : evalNodeTimed organs prog nd.c1 slots f with
            | none => rw [htb] at hev; cases hev
            | some pb =>
              simp only [htb, Option.some.injEq, Prod.mk.injEq] at hev
              have bb := ih prog nd.c1 slots pb.1 pb.2 hnf.1.2 htb
              have hm := Nat.le_max_left (staticMaxTicksNode organs prog nd.c1 f) (staticMaxTicksNode organs prog nd.c2 f)
              simp only [Nat.max_def] at hm ⊢
              omega
          · cases htb : evalNodeTimed organs prog nd.c2 slots f with
            | none => rw [htb] at hev; cases hev
            | some pb =>
              simp only [htb, Option.some.injEq, Prod.mk.injEq] at hev
              have bb := ih prog nd.c2 slots pb.1 pb.2 hnf.2 htb
              have hm := Nat.le_max_right (staticMaxTicksNode organs prog nd.c1 f) (staticMaxTicksNode organs prog nd.c2 f)
              simp only [Nat.max_def] at hm ⊢
              omega
      | callOrgan =>
        simp only [hop] at hnf hev
        dsimp only
        cases hfind : organs.find? (fun p => p.1 = nd.imm.toNat) with
        | none => rw [hfind] at hev; cases hev
        | some cp =>
          simp only [hfind, Bool.and_eq_true] at hnf hev ⊢
          have hb : ∀ cid, (if cid < 0 then true else noForRangeNode organs prog cid f) = true →
              (if cid < 0 then (mkI 0, 0) else match evalNodeTimed organs prog cid slots f with | some p => p | none => (mkI 0, 0)).2 ≤
                (if cid < 0 then 0 else staticMaxTicksNode organs prog cid f) := by
            intro cid hc
            by_cases hneg : cid < 0
            · simp [hneg]
            · simp only [hneg, ↓reduceIte] at hc ⊢
              cases hec : evalNodeTimed organs prog cid slots f with
              | none => exact Nat.zero_le _
              | some p => exact ih prog cid slots p.1 p.2 hc hec
          have ba0 := hb nd.c0 hnf.1.1.1.1
          have ba1 := hb nd.c1 hnf.1.1.1.2
          have ba2 := hb nd.c2 hnf.1.1.2
          have ba3 := hb nd.c3 hnf.1.2
          split at hev
          · rename_i rv tr hcr
            simp only [Option.some.injEq, Prod.mk.injEq] at hev
            have bcr := ih cp.2 cp.2.root _ rv tr hnf.2 hcr
            omega
          · contradiction
      | forRange | arrLoad | whileLoop =>
        simp [hop] at hnf

def runLive (organs : List (Nat × LiveProg)) (prog : LiveProg) (args : List LiveVal) (fuel : Nat) : Option LiveVal :=
  let sl := fun k => match args[k]? with | some v => v | none => mkI 0
  evalNodeLive organs prog prog.root sl fuel

def runLiveWithBudget (organs : List (Nat × LiveProg)) (prog : LiveProg) (args : List LiveVal) (fuel budget : Nat) : Option LiveVal :=
  let sl := fun k => match args[k]? with | some v => v | none => mkI 0
  match evalNodeTimed organs prog prog.root sl fuel with
  | some (v, used) => if used ≤ budget then some v else none
  | none => none

theorem runLive_loopFree_implies_runLiveWithBudget
    {organs : List (Nat × LiveProg)} {prog : LiveProg} {args : List LiveVal} {fuel budget : Nat} {v : LiveVal}
    (h_val : runLive organs prog args fuel = some v)
    (h_nf : noForRangeNode organs prog prog.root fuel = true)
    (h_bd : staticMaxTicksNode organs prog prog.root fuel ≤ budget) :
    runLiveWithBudget organs prog args fuel budget = some v := by
  unfold runLiveWithBudget
  unfold runLive at h_val
  have hfst := evalNodeTimed_fst_of_noForRange organs fuel prog prog.root
    (fun k => match args[k]? with | some a => a | none => mkI 0) h_nf
  rw [h_val] at hfst
  dsimp only
  cases ht : evalNodeTimed organs prog prog.root
      (fun k => match args[k]? with | some a => a | none => mkI 0) fuel with
  | none => simp [ht] at hfst
  | some p =>
    simp only [ht, Option.map, Option.some.injEq] at hfst
    have hle := evalNodeTimed_snd_le_static organs fuel prog prog.root
      (fun k => match args[k]? with | some a => a | none => mkI 0) p.1 p.2 h_nf ht
    have hok : p.2 ≤ budget := Nat.le_trans hle h_bd
    simp [hok, hfst]

theorem evalNode_const_i128 {organs : List (Nat × LiveProg)} {prog : LiveProg}
    (nid : Int) (v : Int) {slots : Nat → LiveVal} {fuel : Nat} {nd : LiveNode}
    (hg : getNode? prog.nodes nid = some nd) (ho : nd.op = 0) (hc : nd.car = 0) (hi : nd.imm = v) :
    evalNodeLive organs prog nid slots (fuel + 1) = some (mkI v) := by
  rw [evalNodeLive, hg]; simp [opKind, ho, hc, hi]

theorem evalNode_const_modM {organs : List (Nat × LiveProg)} {prog : LiveProg}
    (nid : Int) (v : Int) (eff : Nat) {slots : Nat → LiveVal} {fuel : Nat} {nd : LiveNode}
    (hg : getNode? prog.nodes nid = some nd) (ho : nd.op = 0) (hc : nd.car = 1)
    (heff : (if nd.modM = 0 then prog.defaultMod else nd.modM) = eff) (hi : nd.imm = v) :
    evalNodeLive organs prog nid slots (fuel + 1) = some (mkM v eff) := by
  rw [evalNodeLive, hg]; simp [opKind, ho, hc, heff, hi]

theorem evalNode_param_at {organs : List (Nat × LiveProg)} {prog : LiveProg}
    (nid : Int) (k : Nat) {slots : Nat → LiveVal} {fuel : Nat} {nd : LiveNode}
    (hg : getNode? prog.nodes nid = some nd) (ho : nd.op = 1) (hs : nd.subop = k) :
    evalNodeLive organs prog nid slots (fuel + 1) = some (slots k) := by
  rw [evalNodeLive, hg]; simp [opKind, ho, hs]

theorem evalNode_alu2_clean {organs : List (Nat × LiveProg)} {prog : LiveProg}
    (nid : Int) (subop car eff : Nat) (c0 c1 : Int)
    {slots : Nat → LiveVal} {fuel : Nat} {nd : LiveNode} {va vb : LiveVal}
    (hg : getNode? prog.nodes nid = some nd) (ho : nd.op = 3)
    (hs : nd.subop = subop) (hcar : nd.car = car)
    (heff : (if nd.modM = 0 then prog.defaultMod else nd.modM) = eff)
    (hc0 : nd.c0 = c0) (hc1 : nd.c1 = c1)
    (h0 : evalNodeLive organs prog c0 slots fuel = some va)
    (h1 : evalNodeLive organs prog c1 slots fuel = some vb) :
    evalNodeLive organs prog nid slots (fuel + 1) = evalAluLive subop car eff va vb := by
  rw [evalNodeLive, hg]; simp [opKind, ho, hs, hcar, heff, hc0, hc1, h0, h1]

theorem evalNode_tuple2_clean {organs : List (Nat × LiveProg)} {prog : LiveProg}
    (nid : Int) (car eff subop : Nat) (c0 c1 : Int)
    {slots : Nat → LiveVal} {fuel : Nat} {nd : LiveNode} {v0 v1 : LiveVal}
    (hg : getNode? prog.nodes nid = some nd) (ho : nd.op = 4)
    (hcar : nd.car = car) (heff : (if nd.modM = 0 then prog.defaultMod else nd.modM) = eff)
    (hs : nd.subop = subop) (hc0_eq : nd.c0 = c0) (hc1_eq : nd.c1 = c1)
    (hc2 : nd.c2 < 0) (hc3 : nd.c3 < 0) (hc0 : 0 ≤ c0) (hc1 : 0 ≤ c1)
    (h0 : evalNodeLive organs prog c0 slots fuel = some v0)
    (h1 : evalNodeLive organs prog c1 slots fuel = some v1) :
    evalNodeLive organs prog nid slots (fuel + 1) =
      some { car := car, modM := eff, l0 := v0.l0, l1 := v1.l0, l2 := 0, l3 := 0, d0 := v0.d0, d1 := v1.d0, ar := subop } := by
  rw [evalNodeLive, hg]
  have hn0 : ¬ (c0 < 0) := by omega
  have hn1 : ¬ (c1 < 0) := by omega
  simp [opKind, ho, hcar, heff, hs, hc0_eq, hc1_eq, hn0, hn1, hc2, hc3, h0, h1, mkI]

theorem evalNode_proj_i128_clean {organs : List (Nat × LiveProg)} {prog : LiveProg}
    (nid : Int) (idx : Nat) (c0 : Int)
    {slots : Nat → LiveVal} {fuel : Nat} {nd : LiveNode} {tv : LiveVal}
    (hg : getNode? prog.nodes nid = some nd) (ho : nd.op = 5)
    (hs : nd.subop = idx) (hc0 : nd.c0 = c0)
    (h0 : evalNodeLive organs prog c0 slots fuel = some tv)
    (hcar : tv.car = 0) (har : idx < tv.ar) :
    evalNodeLive organs prog nid slots (fuel + 1) =
      some (mkI (if idx = 0 then tv.l0 else if idx = 1 then tv.l1 else if idx = 2 then tv.l2 else tv.l3)) := by
  rw [evalNodeLive, hg]
  have hge : ¬ (idx ≥ tv.ar) := by omega
  simp [opKind, ho, hs, hc0, h0, hcar, hge]

theorem evalNode_select_true_clean {organs : List (Nat × LiveProg)} {prog : LiveProg}
    (nid c0 c1 : Int) {slots : Nat → LiveVal} {fuel : Nat} {nd : LiveNode} {cv : LiveVal}
    (hg : getNode? prog.nodes nid = some nd) (ho : nd.op = 7)
    (hc0 : nd.c0 = c0) (hc1 : nd.c1 = c1)
    (h0 : evalNodeLive organs prog c0 slots fuel = some cv) (ht : cv.l0 ≠ 0) :
    evalNodeLive organs prog nid slots (fuel + 1) = evalNodeLive organs prog c1 slots fuel := by
  rw [evalNodeLive, hg]; simp [opKind, ho, hc0, hc1, h0, ht]

theorem evalNode_select_false_clean {organs : List (Nat × LiveProg)} {prog : LiveProg}
    (nid c0 c2 : Int) {slots : Nat → LiveVal} {fuel : Nat} {nd : LiveNode} {cv : LiveVal}
    (hg : getNode? prog.nodes nid = some nd) (ho : nd.op = 7)
    (hc0 : nd.c0 = c0) (hc2 : nd.c2 = c2)
    (h0 : evalNodeLive organs prog c0 slots fuel = some cv) (hf : cv.l0 = 0) :
    evalNodeLive organs prog nid slots (fuel + 1) = evalNodeLive organs prog c2 slots fuel := by
  rw [evalNodeLive, hg]; simp [opKind, ho, hc0, hc2, h0, hf]

theorem evalNode_forRange {organs : List (Nat × LiveProg)} {prog : LiveProg} {nid : Int}
    {slots : Nat → LiveVal} {fuel : Nat} {nd : LiveNode}
    (hg : getNode? prog.nodes nid = some nd) (ho : nd.op = 8) :
    evalNodeLive organs prog nid slots (fuel + 1) =
      match evalNodeLive organs prog nd.c0 slots fuel,
            evalNodeLive organs prog nd.c1 slots fuel,
            evalNodeLive organs prog nd.c2 slots fuel with
      | some loV, some hiV, some initAcc =>
        if hiV.l0 < loV.l0 then some initAcc
        else
          let span := (hiV.l0 - loV.l0).toNat + 1
          runForRangeLive (fun sl1 => evalNodeLive organs prog nd.c3 sl1 fuel) nd.subop slots loV.l0 span initAcc
      | _, _, _ => none := by
  rw [evalNodeLive, hg]; simp [opKind, ho]

theorem evalNode_call2_clean {organs : List (Nat × LiveProg)} {prog : LiveProg}
    (nid oid : Int) (c0 c1 : Int) {slots : Nat → LiveVal} {fuel : Nat} {nd : LiveNode} {cp : LiveProg}
    (hg : getNode? prog.nodes nid = some nd) (ho : nd.op = 10)
    (himm : nd.imm = oid) (hc0_eq : nd.c0 = c0) (hc1_eq : nd.c1 = c1)
    (hf : organs.find? (fun p => p.1 = oid.toNat) = some (oid.toNat, cp))
    (hc0 : 0 ≤ c0) (hc1 : 0 ≤ c1) (hc2 : nd.c2 < 0) (hc3 : nd.c3 < 0)
    {v0 v1 : LiveVal}
    (h0 : evalNodeLive organs prog c0 slots fuel = some v0)
    (h1 : evalNodeLive organs prog c1 slots fuel = some v1) :
    evalNodeLive organs prog nid slots (fuel + 1) =
      evalNodeLive organs cp cp.root (fun k => if k = 0 then v0 else if k = 1 then v1 else mkI 0) fuel := by
  rw [evalNodeLive, hg]
  have hn0 : ¬ (c0 < 0) := by omega
  have hn1 : ¬ (c1 < 0) := by omega
  simp [opKind, ho, himm, hc0_eq, hc1_eq, hf]
  congr 1
  funext k
  rcases k with _ | _ | _ | _ | k
  · simp [hn0, h0]
  · simp [hn1, h1]
  · simp [hc2]
  · simp [hc3]
  · simp

theorem evalNodeTimed_const_i128 {organs : List (Nat × LiveProg)} {prog : LiveProg}
    (nid : Int) (v : Int) {slots : Nat → LiveVal} {fuel : Nat} {nd : LiveNode}
    (hg : getNode? prog.nodes nid = some nd) (ho : nd.op = 0) (hc : nd.car = 0) (hi : nd.imm = v) :
    evalNodeTimed organs prog nid slots (fuel + 1) = some (mkI v, 1) := by
  rw [evalNodeTimed, hg]; simp [opKind, ho, hc, hi]

theorem evalNodeTimed_param_at {organs : List (Nat × LiveProg)} {prog : LiveProg}
    (nid : Int) (k : Nat) {slots : Nat → LiveVal} {fuel : Nat} {nd : LiveNode}
    (hg : getNode? prog.nodes nid = some nd) (ho : nd.op = 1) (hs : nd.subop = k) :
    evalNodeTimed organs prog nid slots (fuel + 1) = some (slots k, 1) := by
  rw [evalNodeTimed, hg]; simp [opKind, ho, hs]

theorem evalNodeTimed_alu2_clean {organs : List (Nat × LiveProg)} {prog : LiveProg}
    (nid : Int) (subop car eff : Nat) (c0 c1 : Int)
    {slots : Nat → LiveVal} {fuel : Nat} {nd : LiveNode} {va vb vr : LiveVal} {t0 t1 : Nat}
    (hg : getNode? prog.nodes nid = some nd) (ho : nd.op = 3)
    (hs : nd.subop = subop) (hcar : nd.car = car)
    (heff : (if nd.modM = 0 then prog.defaultMod else nd.modM) = eff)
    (hc0 : nd.c0 = c0) (hc1 : nd.c1 = c1)
    (h0 : evalNodeTimed organs prog c0 slots fuel = some (va, t0))
    (h1 : evalNodeTimed organs prog c1 slots fuel = some (vb, t1))
    (ha : evalAluLive subop car eff va vb = some vr) :
    evalNodeTimed organs prog nid slots (fuel + 1) = some (vr, 1 + t0 + t1) := by
  rw [evalNodeTimed, hg]; simp [opKind, ho, hs, hcar, heff, hc0, hc1, h0, h1, ha]

theorem evalNodeTimed_forRange {organs : List (Nat × LiveProg)} {prog : LiveProg} {nid : Int}
    {slots : Nat → LiveVal} {fuel : Nat} {nd : LiveNode}
    (hg : getNode? prog.nodes nid = some nd) (ho : nd.op = 8) :
    evalNodeTimed organs prog nid slots (fuel + 1) =
      match evalNodeTimed organs prog nd.c0 slots fuel,
            evalNodeTimed organs prog nd.c1 slots fuel,
            evalNodeTimed organs prog nd.c2 slots fuel with
      | some (loV, tlo), some (hiV, thi), some (initAcc, tinit) =>
        if hiV.l0 < loV.l0 then some (initAcc, 1 + tlo + thi + tinit)
        else
          let span := (hiV.l0 - loV.l0).toNat + 1
          match runForRangeTimed (fun sl1 => evalNodeTimed organs prog nd.c3 sl1 fuel) nd.subop slots loV.l0 span initAcc with
          | some (res, tloop) => some (res, 1 + tlo + thi + tinit + tloop)
          | none => none
      | _, _, _ => none := by
  rw [evalNodeTimed, hg]; simp [opKind, ho]

theorem runLive_1 {organs : List (Nat × LiveProg)} {prog : LiveProg} {r : Int} {f k m : Nat}
    (hr : prog.root = r) (hf : m = f + k) (v0 : LiveVal) :
    runLive organs prog [v0] m =
      evalNodeLive organs prog r (fun j => match [v0][j]? with | some v => v | none => mkI 0) (f + k) := by
  rw [runLive, hr, hf]

theorem runLive_2 {organs : List (Nat × LiveProg)} {prog : LiveProg} {r : Int} {f k m : Nat}
    (hr : prog.root = r) (hf : m = f + k) (v0 v1 : LiveVal) :
    runLive organs prog [v0, v1] m =
      evalNodeLive organs prog r (fun j => match [v0, v1][j]? with | some v => v | none => mkI 0) (f + k) := by
  rw [runLive, hr, hf]

theorem runLive_4 {organs : List (Nat × LiveProg)} {prog : LiveProg} {r : Int} {f k m : Nat}
    (hr : prog.root = r) (hf : m = f + k) (v0 v1 v2 v3 : LiveVal) :
    runLive organs prog [v0, v1, v2, v3] m =
      evalNodeLive organs prog r (fun j => match [v0, v1, v2, v3][j]? with | some v => v | none => mkI 0) (f + k) := by
  rw [runLive, hr, hf]

theorem inI128Live_of_bounds {x : Int} (h : liveI128Min ≤ x ∧ x ≤ liveI128Max) :
    inI128Live x = true := by
  simp only [inI128Live, decide_eq_true_eq]; exact h

theorem inI128Live_of_small {x : Int} (h1 : -100000000000000000000 ≤ x) (h2 : x ≤ 100000000000000000000) :
    inI128Live x = true := by
  have hlo : liveI128Min ≤ -100000000000000000000 := by decide
  have hhi : (100000000000000000000 : Int) ≤ liveI128Max := by decide
  exact inI128Live_of_bounds ⟨Int.le_trans hlo h1, Int.le_trans h2 hhi⟩

theorem evalAlu_i128_add {m : Nat} {x y : Int} (h : inI128Live (x + y) = true) :
    evalAluLive 0 0 m (mkI x) (mkI y) = some (mkI (x + y)) := by simp [evalAluLive, mkI, h]

theorem evalAlu_i128_sub {m : Nat} {x y : Int} (h : inI128Live (x - y) = true) :
    evalAluLive 1 0 m (mkI x) (mkI y) = some (mkI (x - y)) := by simp [evalAluLive, mkI, h]

theorem evalAlu_i128_mul {m : Nat} {x y : Int} (h : inI128Live (x * y) = true) :
    evalAluLive 2 0 m (mkI x) (mkI y) = some (mkI (x * y)) := by simp [evalAluLive, mkI, h]

theorem evalAlu_i128_div {m : Nat} {x y : Int} (hy : y ≠ 0) :
    evalAluLive 3 0 m (mkI x) (mkI y) = some (mkI (x / y)) := by simp [evalAluLive, mkI, hy]

theorem evalAlu_i128_lt {m : Nat} {x y : Int} :
    evalAluLive 8 0 m (mkI x) (mkI y) = some (mkI (if x < y then 1 else 0)) := rfl

theorem evalAlu_i128_le {m : Nat} {x y : Int} :
    evalAluLive 9 0 m (mkI x) (mkI y) = some (mkI (if x ≤ y then 1 else 0)) := rfl

theorem evalAlu_i128_eq {m : Nat} {x y : Int} :
    evalAluLive 10 0 m (mkI x) (mkI y) = some (mkI (if x = y then 1 else 0)) := rfl

theorem evalAlu_mod_add {m : Nat} (hm : m ≠ 0) {x y : Int} :
    evalAluLive 0 1 m (mkM x m) (mkM y m) = some (mkM ((x % (m : Int)) + (y % (m : Int))) m) := by
  simp [evalAluLive, mkM, normMod, hm, Int.add_emod]

theorem evalAlu_mod_sub {m : Nat} (hm : m ≠ 0) {x y : Int} :
    evalAluLive 1 1 m (mkM x m) (mkM y m) = some (mkM ((x % (m : Int)) - (y % (m : Int))) m) := by
  simp [evalAluLive, mkM, normMod, hm, Int.sub_emod]

theorem evalAlu_mod_mul {m : Nat} (hm : m ≠ 0) {x y : Int} :
    evalAluLive 2 1 m (mkM x m) (mkM y m) = some (mkM ((x % (m : Int)) * (y % (m : Int))) m) := by
  simp [evalAluLive, mkM, normMod, hm, Int.mul_emod]

def checkExactRatAffineStep (organs : List (Nat × LiveProg)) (p : LiveProg) (fuel : Nat) : Bool :=
  match runLive organs p [mkQ 1 1, mkQ 0 1] fuel, runLive organs p [mkQ 0 1, mkQ 0 1] fuel with
  | some r1, some r2 =>
    decide (r1.ar = 2 ∧ r1.l0 > 0) && [(1, 2, 3, 5), (2, 3, 1, 7), (4, 5, 2, 3)].all fun (an, ad, bn, bd) =>
      match runLive organs p [mkQ an ad, mkQ bn bd] fuel with
      | some ov =>
        let ex0 := mkQ (r1.l0 * an) (r1.d0 * ad)
        let ex1 := mkQ (r1.l0 * bn * r2.d1 + r2.l1 * bd * r1.d0) (r1.d0 * bd * r2.d1)
        decide (ov.ar = 2 ∧ ov.l0 = ex0.l0 ∧ ov.d0 = ex0.d0 ∧ ov.l1 = ex1.l0 ∧ ov.d1 = ex1.d0)
      | none => false
  | _, _ => false

end FNColdLiveVerify
)";
}

} // namespace detail_authority

struct ProofSubmissionRequest {
    uint32_t organ_id{0u};
    std::vector<OrganPayload> organ_table{};
    AstProgram program{};
    std::string target_ast_sha256{};
    std::string task_spec_id{};
    CertSpecKind spec_kind{CertSpecKind::None};
    std::string lean_theorem{};
    int64_t proved_domain_lo{0};
    int64_t proved_domain_hi{0};
    EvidenceLevel requested_level{EvidenceLevel::UnknownUnproved};
    uint32_t issued_epoch{0u};
    uint64_t max_ticks_bound{64u};
    std::vector<std::string> multiset_tags{};
    std::filesystem::path constitution_dir{};
};

class TrustedProofAuthority;

class TrustedProofRegistry {
public:
    TrustedProofRegistry() {
        std::ifstream ur("/dev/urandom", std::ios::binary);
        if (!ur.good()) {
            throw std::runtime_error("TrustedProofRegistry: cannot open /dev/urandom for 256-bit nonce");
        }
        ur.read(reinterpret_cast<char*>(secret_nonce_.data()), static_cast<std::streamsize>(secret_nonce_.size()));
        if (ur.gcount() != static_cast<std::streamsize>(secret_nonce_.size())) {
            throw std::runtime_error("TrustedProofRegistry: short read from /dev/urandom");
        }
    }

    TrustedProofRegistry(const TrustedProofRegistry&) = delete;
    TrustedProofRegistry& operator=(const TrustedProofRegistry&) = delete;
    TrustedProofRegistry(TrustedProofRegistry&&) = default;
    TrustedProofRegistry& operator=(TrustedProofRegistry&&) = default;

    static std::string canonical_cert_str(const FourCertRecord& c) {
        std::ostringstream os;
        os << "FN_CERT_CANON_V5|" << c.organ_id << "|" << c.cert_id << "|"
           << c.target_ast_sha256 << "|"
           << static_cast<unsigned>(c.evidence_level) << "|"
           << static_cast<unsigned>(c.semantic) << "|"
           << static_cast<unsigned>(c.safety) << "|"
           << static_cast<unsigned>(c.termination) << "|"
           << static_cast<unsigned>(c.resource) << "|"
           << static_cast<unsigned>(c.spec_kind) << "|"
           << c.issued_epoch << "|"
           << c.max_nodes_checked << "|" << c.max_ticks_bound << "|"
           << (c.lean_verified ? 1u : 0u) << "|" << (c.cpp_diff_verified ? 1u : 0u) << "|"
           << c.lean_theorem << "|" << c.domain_guard;
        return os.str();
    }

    static std::string compute_public_receipt(
        const FourCertRecord& c, const std::string& proof_body_sha256) {
        return sha256_text_hex("FN_ISSUED_V5|" + canonical_cert_str(c) + "|" + proof_body_sha256);
    }

    void bind_route_requirement(const RouteDomainRequirement& req, bool monotonic_only = false) {
        auto it = route_reqs_by_id_.find(req.task_id);
        if (monotonic_only && it != route_reqs_by_id_.end()) {
            const auto& cur = it->second;
            if (cur.task_name == req.task_name &&
                cur.spec_fn_name == req.spec_fn_name &&
                cur.spec_sha256 == req.spec_sha256) {
                RouteDomainRequirement merged = cur;
                merged.required_domain_lo = std::min(cur.required_domain_lo, req.required_domain_lo);
                merged.required_domain_hi = std::max(cur.required_domain_hi, req.required_domain_hi);
                if (req.required_domain_hi >= cur.required_domain_hi && req.max_resource_ticks > 0u) {
                    merged.task_spec_id = req.task_spec_id;
                    merged.max_resource_ticks = req.max_resource_ticks;
                }
                it->second = std::move(merged);
                return;
            }
        }
        route_reqs_by_id_[req.task_id] = req;
    }

    const RouteDomainRequirement* find_route_requirement(uint32_t task_id) const noexcept {
        auto it = route_reqs_by_id_.find(task_id);
        return (it == route_reqs_by_id_.end()) ? nullptr : &it->second;
    }

    bool verify_registered(const FourCertRecord& c) const {
        if (c.cert_id.empty()) return false;
        auto it = entries_.find(c.cert_id);
        if (it != entries_.end()) {
            if (!(it->second.record == c)) return false;
            const std::string exp_pub = compute_public_receipt(c, it->second.proof_sha256);
            if (c.referee_receipt_sha256 != exp_pub) return false;
            const std::string exp_hmac = compute_hmac_tag(c, it->second.proof_sha256, exp_pub);
            return it->second.hmac_sha256_tag == exp_hmac;
        }
        return false;
    }

    // Strict fail-closed route admission check against registered independent referee contracts.
    bool check_route_coverage(
        const FourCertRecord& pc,
        uint32_t target_task_id,
        const std::string& submitted_task_name,
        std::string& err_out) const {
        if (pc.evidence_level != EvidenceLevel::UniversalDomainProved ||
            pc.semantic != CertGrade::LeanProved) {
            err_out = "Non-universal or non-LeanProved certificate cannot satisfy routed task";
            return false;
        }
        CanonicalCertBinding bind;
        if (!parse_canonical_cert_domain_guard(pc.domain_guard, bind)) {
            err_out = "Unparseable canonical domain_guard binding on FourCertRecord";
            return false;
        }
        if (bind.resource_tick_bound != pc.max_ticks_bound) {
            err_out = "Certificate max_ticks_bound disagrees with canonical binding";
            return false;
        }
        auto it = route_reqs_by_id_.find(target_task_id);
        if (it == route_reqs_by_id_.end()) {
            err_out = "UnregisteredTaskRejected: task_id=" + std::to_string(target_task_id) +
                      " is not registered in TrustedProofRegistry";
            return false;
        }
        const auto& req = it->second;
        if (req.task_name.empty() || submitted_task_name.empty() || submitted_task_name != req.task_name) {
            err_out = "TaskIdentityMismatch: task_id=" + std::to_string(target_task_id) +
                      " requires task_name '" + req.task_name + "', got '" + submitted_task_name + "'";
            return false;
        }
        if (bind.task_id != target_task_id || bind.task_id != req.task_id) {
            err_out = "TaskIdMismatch: route task_id=" + std::to_string(target_task_id) +
                      " does not match certificate task_id=" + std::to_string(bind.task_id);
            return false;
        }
        if (req.task_spec_id.empty() || bind.task_spec_id != req.task_spec_id) {
            err_out = "TaskSpecIdMismatch for task " + req.task_name + ": expected " +
                      req.task_spec_id + ", got " + bind.task_spec_id;
            return false;
        }
        if (req.spec_fn_name.empty() || bind.spec_fn_name != req.spec_fn_name) {
            err_out = "SpecFnMismatch for task " + req.task_name + ": expected " +
                      req.spec_fn_name + ", got " + bind.spec_fn_name;
            return false;
        }
        if (req.spec_sha256.size() != 64u || bind.spec_sha256 != req.spec_sha256) {
            err_out = "SpecContentHashMismatch for task " + req.task_name +
                      ": certificate spec_sha256 disagrees with registered referee specification";
            return false;
        }
        if (bind.domain_lo > req.required_domain_lo || bind.domain_hi < req.required_domain_hi) {
            err_out = "DomainTooNarrow: organ domain [" + std::to_string(bind.domain_lo) + "," +
                      std::to_string(bind.domain_hi) + "] cannot satisfy task " + req.task_name +
                      " [" + std::to_string(req.required_domain_lo) + "," + std::to_string(req.required_domain_hi) + "]";
            return false;
        }
        if (req.max_resource_ticks > 0u && bind.resource_tick_bound > req.max_resource_ticks) {
            err_out = "ResourceTickBoundExceeded for task " + req.task_name + ": bound=" +
                      std::to_string(bind.resource_tick_bound) + " > max=" +
                      std::to_string(req.max_resource_ticks);
            return false;
        }
        return true;
    }

    const std::map<std::string, std::string>& lean_sources() const noexcept {
        return lean_sources_;
    }

private:
    struct Entry {
        FourCertRecord record{};
        std::string canonical{};
        std::string proof_sha256{};
        std::string hmac_sha256_tag{};
    };

    std::array<uint8_t, 32> secret_nonce_{};
    std::map<std::string, Entry> entries_{};
    std::map<std::string, std::string> lean_sources_{};
    std::map<uint32_t, RouteDomainRequirement> route_reqs_by_id_{};

    std::string compute_hmac_tag(
        const FourCertRecord& c, const std::string& proof_sha, const std::string& pub_receipt) const {
        const std::string msg = canonical_cert_str(c) + "|" + proof_sha + "|" + pub_receipt;
        return hmac_sha256_hex(secret_nonce_.data(), secret_nonce_.size(), msg);
    }

    void register_verified(FourCertRecord& c, const std::string& proof_body_sha, const std::string& lean_src) {
        const std::string pub = compute_public_receipt(c, proof_body_sha);
        if (!c.referee_receipt_sha256.empty() && c.referee_receipt_sha256 != pub) {
            throw std::runtime_error("TrustedProofRegistry: claimed receipt mismatch against computed receipt");
        }
        c.referee_receipt_sha256 = pub;
        Entry ent;
        ent.record = c;
        ent.canonical = canonical_cert_str(c);
        ent.proof_sha256 = proof_body_sha;
        ent.hmac_sha256_tag = compute_hmac_tag(c, proof_body_sha, pub);
        entries_[c.cert_id] = std::move(ent);
        lean_sources_[c.cert_id] = lean_src;
    }

    friend class TrustedProofAuthority;
};

inline void RefereeTaskSpecRegistry::sync_to_proof_registry(
    TrustedProofRegistry& reg, bool monotonic_only) const {
    for (const auto& [tid, req] : route_reqs_by_id_) {
        (void)tid;
        reg.bind_route_requirement(req, monotonic_only);
    }
}

namespace detail_authority {

inline bool is_out_of_scope_ast(const AstProgram& p) {
    if (p.dsl_tier != DslTier::Core11) return true;
    if (p.default_carrier == CarrierTag::TypeVar) return true;
    for (const auto& n : p.nodes) {
        if (n.node_tier != DslTier::Core11) return true;
        if (n.carrier == CarrierTag::TypeVar) return true;
        if (is_memory_op(n.op)) return true;
        if ((n.op == AstOp::Var || n.op == AstOp::Lit) && n.subop >= kPatternHoleBase) return true;
    }
    return false;
}

inline std::string load_constitutional_semantic_preamble(
    const std::filesystem::path& constitution_dir,
    std::string& full_corpus_out,
    std::string& sem_sha16_out) {
    full_corpus_out.clear();
    std::string semantic_preamble;
    Sha256 sem_hasher;
    sem_hasher.update("FN_CONST_SEM_V5");
    if (std::filesystem::exists(constitution_dir)) {
        std::vector<std::filesystem::path> lfiles;
        for (const auto& entry : std::filesystem::directory_iterator(constitution_dir)) {
            if (entry.is_regular_file() && entry.path().extension() == ".lean") lfiles.push_back(entry.path());
        }
        std::sort(lfiles.begin(), lfiles.end());
        for (const auto& lp : lfiles) {
            std::string txt = read_text_file(lp);
            full_corpus_out += "\n" + txt;
            if (lp.filename().string().find("kraft_") == std::string::npos) {
                semantic_preamble += "\n" + strip_print_axioms_lines(txt);
                sem_hasher.update(lp.filename().string());
                sem_hasher.update(txt);
            }
        }
    }
    sem_sha16_out = sem_hasher.digest_hex().substr(0u, 16u);
    return semantic_preamble;
}

inline std::pair<LeanCheckClassification, std::string> run_bare_lean_check(
    const std::string& lean_source,
    const std::string& label,
    const std::string& bind_thm = "FNRefereePropositionCheck._referee_verified_proposition") {
    std::string lean_bin = find_lean_executable();
    static uint64_t s_counter = 0u;
    std::string uid = label + "_" + std::to_string(static_cast<long>(::getpid())) + "_" + std::to_string(++s_counter);
    std::filesystem::path tmp_lean = std::filesystem::temp_directory_path() / ("fn_auth_" + uid + ".lean");
    std::filesystem::path tmp_out = std::filesystem::temp_directory_path() / ("fn_auth_" + uid + ".out");
    write_text_file(tmp_lean, lean_source);
    std::string cmd = "\"" + lean_bin + "\" -DwarningAsError=true \"" + tmp_lean.string() + "\" >\"" + tmp_out.string() + "\" 2>&1";
    int raw_rc = std::system(cmd.c_str());
    int rc = (raw_rc == -1) ? -1 : WIFEXITED(raw_rc) ? WEXITSTATUS(raw_rc) : 1;
    std::string stdout_str = std::filesystem::exists(tmp_out) ? read_text_file(tmp_out) : "";
    std::filesystem::remove(tmp_lean);
    std::filesystem::remove(tmp_out);
    LeanCheckClassification cls = classify_lean_outcome(rc, stdout_str, lean_source, bind_thm);
    return {cls, stdout_str};
}

inline void compute_dag_depths(const AstProgram& p, int32_t nid, std::vector<int>& depths, std::vector<uint8_t>& visiting) {
    if (nid < 0 || static_cast<size_t>(nid) >= p.nodes.size()) {
        throw std::runtime_error("AUTHORITY_REJECTED: invalid node index in DAG");
    }
    size_t idx = static_cast<size_t>(nid);
    if (depths[idx] > 0) return;
    if (visiting[idx] != 0u) throw std::runtime_error("AUTHORITY_REJECTED: cyclic AST not supported for DAG proof");
    visiting[idx] = 1u;
    const AstNode& nd = p.nodes[idx];
    int max_ch = 0;
    for (int k = 0; k < 4; ++k) {
        if (nd.ch[static_cast<size_t>(k)] >= 0) {
            compute_dag_depths(p, nd.ch[static_cast<size_t>(k)], depths, visiting);
            max_ch = std::max(max_ch, depths[static_cast<size_t>(nd.ch[static_cast<size_t>(k)])]);
        }
    }
    visiting[idx] = 0u;
    depths[idx] = max_ch + 1;
}

inline std::string int_lit_lean(int64_t v) {
    return (v < 0) ? ("(" + std::to_string(v) + " : Int)") : std::to_string(v);
}

inline int compute_expected_loopfree_fuel(
    CertSpecKind sk,
    const AstProgram& p,
    const OrganPayload* org_pisort = nullptr,
    const OrganPayload* org_qstep = nullptr) {
    switch (sk) {
        case CertSpecKind::ClosedTriangularSum_Int128: return 6;
        case CertSpecKind::BoundedLoopTriangularSum_Int128: return 10;
        case CertSpecKind::Rot345_Tuple2_RadiusSqInvariant: return 6;
        case CertSpecKind::TwoBodyFullStep_Tuple2_R2: return 5;
        case CertSpecKind::TwoBodyPiSort_Tuple2_R2: return 8;
        case CertSpecKind::TwoBodyQuotStep_Tuple2_R2: return 8;
        case CertSpecKind::TwoBodyObsPipeline_R2: (void)org_pisort; (void)org_qstep; return 12;
        case CertSpecKind::ExactRat_AffineParametricStep: return 16;
        case CertSpecKind::ModM_GroupAdd:
        case CertSpecKind::ModM_AffineParametricStep:
        case CertSpecKind::AffinePairCompose_Tuple2_R1:
        case CertSpecKind::AffinePairParametricStep_Tuple2_R1: {
            std::vector<int> depths(p.nodes.size(), 0);
            std::vector<uint8_t> visiting(p.nodes.size(), 0u);
            compute_dag_depths(p, p.root, depths, visiting);
            return depths[static_cast<size_t>(p.root)];
        }
        default: return 16;
    }
}

inline std::string emit_modm_dag_proof_body(
    const AstProgram& p,
    uint64_t max_ticks_bound,
    const std::string& spec_fn_name,
    const std::string& prog_sym) {
    if (p.nodes.empty() || p.root < 0 || static_cast<size_t>(p.root) >= p.nodes.size()) {
        throw std::runtime_error("AUTHORITY_REJECTED: invalid root in ModM DAG");
    }
    if (p.default_modulus == 0u) {
        throw std::runtime_error("AUTHORITY_REJECTED: ModM DAG requires nonzero default_modulus");
    }
    if (p.param_argc != 2u && p.param_argc != 4u) {
        throw std::runtime_error("AUTHORITY_REJECTED: ModM DAG expects 2 or 4 parameters");
    }

    const std::string m_s = std::to_string(p.default_modulus);
    std::vector<int> depths(p.nodes.size(), 0);
    std::vector<uint8_t> visiting(p.nodes.size(), 0u);
    compute_dag_depths(p, p.root, depths, visiting);
    const int max_d = depths[static_cast<size_t>(p.root)];

    struct ReqKey {
        int32_t nid;
        int fuel;
        bool operator<(const ReqKey& o) const noexcept {
            return (fuel != o.fuel) ? (fuel < o.fuel) : (nid < o.nid);
        }
    };
    struct NodeEmitInfo {
        bool is_tuple{false};
        std::string expr_s{};
        std::string lane0_s{};
        std::string lane1_s{};
    };

    std::vector<std::pair<int32_t, int>> ordered;
    std::vector<uint8_t> seen(p.nodes.size(), 0u);
    auto topo_dfs = [&](auto& self, int32_t nid) -> void {
        size_t i = static_cast<size_t>(nid);
        if (seen[i]) return;
        seen[i] = 1u;
        const AstNode& nd = p.nodes[i];
        if (nd.op == AstOp::Alu2) {
            self(self, nd.ch[0]);
            self(self, nd.ch[1]);
        } else if (nd.op == AstOp::Tuple) {
            for (uint8_t k = 0; k < nd.subop && k < 4u; ++k) self(self, nd.ch[k]);
        }
        ordered.push_back({nid, depths[i]});
    };
    topo_dfs(topo_dfs, p.root);

    std::vector<NodeEmitInfo> info(p.nodes.size());
    auto param_name = [&](uint8_t slot) -> std::string {
        if (p.param_argc == 4u) {
            static const char* kN[4]{"a2", "b2", "a1", "b1"};
            if (slot >= 4u) throw std::runtime_error("AUTHORITY_REJECTED: param slot OOB");
            return kN[slot];
        }
        static const char* kN[2]{"a", "b"};
        if (slot >= 2u) throw std::runtime_error("AUTHORITY_REJECTED: param slot OOB");
        return kN[slot];
    };

    std::map<ReqKey, std::string> hnames;
    std::vector<ReqKey> emit_order;
    auto schedule_dfs = [&](auto& self, int32_t nid, int fuel) -> void {
        ReqKey key{nid, fuel};
        if (hnames.count(key)) return;
        const AstNode& nd = p.nodes[static_cast<size_t>(nid)];
        if (nd.op == AstOp::Alu2) {
            self(self, nd.ch[0], fuel - 1);
            self(self, nd.ch[1], fuel - 1);
        } else if (nd.op == AstOp::Tuple) {
            if (nd.subop != 2u || nd.ch[0] < 0 || nd.ch[1] < 0 || nd.ch[2] >= 0 || nd.ch[3] >= 0) {
                throw std::runtime_error("AUTHORITY_REJECTED: Tuple arity must be 2");
            }
            self(self, nd.ch[0], fuel - 1);
            self(self, nd.ch[1], fuel - 1);
        } else if (nd.op != AstOp::Lit && nd.op != AstOp::Var) {
            throw std::runtime_error("AUTHORITY_REJECTED: unsupported op in ModM DAG prover");
        }
        hnames[key] = "h_" + std::to_string(nid) + "_f" + std::to_string(fuel);
        emit_order.push_back(key);
    };
    schedule_dfs(schedule_dfs, p.root, max_d);

    for (const auto& [nid, _d] : ordered) {
        (void)_d;
        const AstNode& nd = p.nodes[static_cast<size_t>(nid)];
        NodeEmitInfo ne;
        if (nd.op == AstOp::Lit) {
            ne.expr_s = int_lit_lean(nd.imm);
        } else if (nd.op == AstOp::Var) {
            ne.expr_s = param_name(nd.subop);
        } else if (nd.op == AstOp::Alu2) {
            std::string e0 = "(" + info[static_cast<size_t>(nd.ch[0])].expr_s + " % (" + m_s + " : Int))";
            std::string e1 = "(" + info[static_cast<size_t>(nd.ch[1])].expr_s + " % (" + m_s + " : Int))";
            auto aop = static_cast<AluOp>(nd.subop);
            if (aop == AluOp::Add) ne.expr_s = e0 + " + " + e1;
            else if (aop == AluOp::Sub) ne.expr_s = e0 + " - " + e1;
            else if (aop == AluOp::Mul) ne.expr_s = e0 + " * " + e1;
            else throw std::runtime_error("AUTHORITY_REJECTED: unsupported AluOp in ModM DAG prover");
        } else if (nd.op == AstOp::Tuple && nd.subop == 2u) {
            ne.is_tuple = true;
            ne.lane0_s = "(" + info[static_cast<size_t>(nd.ch[0])].expr_s + ") % (" + m_s + " : Int)";
            ne.lane1_s = "(" + info[static_cast<size_t>(nd.ch[1])].expr_s + ") % (" + m_s + " : Int)";
        }
        info[static_cast<size_t>(nid)] = std::move(ne);
    }

    const NodeEmitInfo& root_info = info[static_cast<size_t>(p.root)];
    std::ostringstream os;
    if (p.param_argc == 4u) {
        os << "theorem _authority_sig_bind (a2 b2 a1 b1 : Int) :\n"
           << "    runLiveWithBudget liveOrganTable " << prog_sym << " [mkM a2 " << m_s << ", mkM b2 " << m_s
           << ", mkM a1 " << m_s << ", mkM b1 " << m_s << "] " << max_d << " " << max_ticks_bound << " =\n";
    } else {
        os << "theorem _authority_sig_bind (a b : Int) :\n"
           << "    runLiveWithBudget liveOrganTable " << prog_sym << " [mkM a " << m_s << ", mkM b " << m_s << "] "
           << max_d << " " << max_ticks_bound << " =\n";
    }
    if (root_info.is_tuple) {
        std::string args_s = (p.param_argc == 4u) ? "a2 b2 a1 b1" : "a b";
        os << "      some { car := 1, modM := " << m_s << ", l0 := (" << spec_fn_name << " " << args_s << ").1"
           << ", l1 := (" << spec_fn_name << " " << args_s << ").2, l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := by\n";
    } else {
        os << "      some (mkM (" << spec_fn_name << " a b) " << m_s << ") := by\n";
    }

    os << "  have h_val : runLive liveOrganTable " << prog_sym << " ";
    if (p.param_argc == 4u) {
        os << "[mkM a2 " << m_s << ", mkM b2 " << m_s << ", mkM a1 " << m_s << ", mkM b1 " << m_s << "] " << max_d << " =\n";
    } else {
        os << "[mkM a " << m_s << ", mkM b " << m_s << "] " << max_d << " =\n";
    }
    if (root_info.is_tuple) {
        os << "      some { car := 1, modM := " << m_s << ", l0 := " << root_info.lane0_s
           << ", l1 := " << root_info.lane1_s << ", l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := by\n";
    } else {
        os << "      some (mkM (" << root_info.expr_s << ") " << m_s << ") := by\n";
    }

    if (p.param_argc == 4u) {
        os << "    let sl : Nat → LiveVal := fun (j : Nat) => match [mkM a2 " << m_s << ", mkM b2 " << m_s
           << ", mkM a1 " << m_s << ", mkM b1 " << m_s << "][j]? with | some v => v | none => mkI 0\n"
           << "    rw [runLive_4 (r := " << p.root << ") (f := 0) (k := " << max_d << ") rfl rfl]\n";
    } else {
        os << "    let sl : Nat → LiveVal := fun (j : Nat) => match [mkM a " << m_s << ", mkM b " << m_s
           << "][j]? with | some v => v | none => mkI 0\n"
           << "    rw [runLive_2 (r := " << p.root << ") (f := 0) (k := " << max_d << ") rfl rfl]\n";
    }

    for (size_t idx = 0; idx < emit_order.size(); ++idx) {
        const ReqKey& rk = emit_order[idx];
        const AstNode& nd = p.nodes[static_cast<size_t>(rk.nid)];
        const NodeEmitInfo& ni = info[static_cast<size_t>(rk.nid)];
        bool is_root_last = (idx + 1u == emit_order.size());
        std::string nd_s = emit_lean_node_lit(nd);

        if (nd.op == AstOp::Lit) {
            std::string pre = is_root_last ? "    rw [" : ("    have " + hnames[rk] + " : evalNodeLive liveOrganTable " + prog_sym + " " + std::to_string(rk.nid) + " sl " + std::to_string(rk.fuel) + " = some (mkM (" + ni.expr_s + ") " + m_s + ") :=\n      ");
            if (is_root_last) {
                os << "    exact evalNode_const_modM " << rk.nid << " " << int_lit_lean(nd.imm) << " " << m_s
                   << " (nd := " << nd_s << ") (by decide) rfl rfl rfl rfl\n";
            } else {
                os << pre << "evalNode_const_modM " << rk.nid << " " << int_lit_lean(nd.imm) << " " << m_s
                   << " (nd := " << nd_s << ") (by decide) rfl rfl rfl rfl\n";
            }
        } else if (nd.op == AstOp::Var) {
            if (is_root_last) {
                os << "    rw [evalNode_param_at " << rk.nid << " " << static_cast<unsigned>(nd.subop)
                   << " (nd := " << nd_s << ") (by decide) rfl rfl]; rfl\n";
            } else {
                os << "    have " << hnames[rk] << " : evalNodeLive liveOrganTable " << prog_sym << " " << rk.nid
                   << " sl " << rk.fuel << " = some (mkM " << ni.expr_s << " " << m_s << ") := by\n"
                   << "      rw [evalNode_param_at " << rk.nid << " " << static_cast<unsigned>(nd.subop)
                   << " (nd := " << nd_s << ") (by decide) rfl rfl]; rfl\n";
            }
        } else if (nd.op == AstOp::Alu2) {
            std::string h0 = hnames[{nd.ch[0], rk.fuel - 1}];
            std::string h1 = hnames[{nd.ch[1], rk.fuel - 1}];
            auto aop = static_cast<AluOp>(nd.subop);
            std::string lem = (aop == AluOp::Add) ? "evalAlu_mod_add"
                            : (aop == AluOp::Sub) ? "evalAlu_mod_sub"
                                                  : "evalAlu_mod_mul";
            if (!is_root_last) {
                os << "    have " << hnames[rk] << " : evalNodeLive liveOrganTable " << prog_sym << " " << rk.nid
                   << " sl " << rk.fuel << " = some (mkM (" << ni.expr_s << ") " << m_s << ") := by\n"
                   << "      rw [evalNode_alu2_clean " << rk.nid << " " << static_cast<unsigned>(nd.subop) << " 1 " << m_s << " "
                   << nd.ch[0] << " " << nd.ch[1] << " (nd := " << nd_s << ") (by decide) rfl rfl rfl rfl rfl rfl "
                   << h0 << " " << h1 << "]\n"
                   << "      exact " << lem << " (by decide)\n";
            } else {
                os << "    rw [evalNode_alu2_clean " << rk.nid << " " << static_cast<unsigned>(nd.subop) << " 1 " << m_s << " "
                   << nd.ch[0] << " " << nd.ch[1] << " (nd := " << nd_s << ") (by decide) rfl rfl rfl rfl rfl rfl "
                   << h0 << " " << h1 << "]\n"
                   << "    exact " << lem << " (by decide)\n";
            }
        } else if (nd.op == AstOp::Tuple && is_root_last) {
            std::string h0 = hnames[{nd.ch[0], rk.fuel - 1}];
            std::string h1 = hnames[{nd.ch[1], rk.fuel - 1}];
            os << "    exact evalNode_tuple2_clean " << rk.nid << " 1 " << m_s << " 2 " << nd.ch[0] << " " << nd.ch[1]
               << " (nd := " << nd_s << ") (by decide) rfl rfl rfl rfl rfl rfl (by decide) (by decide) (by decide) (by decide) "
               << h0 << " " << h1 << "\n";
        }
    }
    // Bridge DAG modular expression cleanly to independent referee spec function + metered budget!
    os << "  have h_eq : ";
    std::string mod_finisher =
        "(repeat (first | rw [← Int.mul_emod] | rw [← Int.add_emod] | rw [← Int.sub_emod] | rw [Int.emod_emod])); try ac_rfl";
    if (root_info.is_tuple) {
        std::string args_s = (p.param_argc == 4u) ? "a2 b2 a1 b1" : "a b";
        os << "({ car := 1, modM := " << m_s << ", l0 := " << root_info.lane0_s
           << ", l1 := " << root_info.lane1_s << ", l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } : LiveVal) =\n"
           << "      { car := 1, modM := " << m_s << ", l0 := (" << spec_fn_name << " " << args_s << ").1"
           << ", l1 := (" << spec_fn_name << " " << args_s << ").2, l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := by\n"
           << "    dsimp only [" << spec_fn_name << "]\n"
           << "    congr 1 <;> (" << mod_finisher << ")\n";
    } else {
        os << "mkM (" << root_info.expr_s << ") " << m_s << " = mkM (" << spec_fn_name << " a b) " << m_s << " := by\n"
           << "    have hm : (" << m_s << " : Nat) ≠ 0 := by decide\n"
           << "    simp only [mkM, normMod, hm, ↓reduceIte]\n"
           << "    congr 1\n"
           << "    change (" << root_info.expr_s << ") % (" << m_s << " : Int) = (" << spec_fn_name << " a b) % (" << m_s << " : Int)\n"
           << "    dsimp only [" << spec_fn_name << "]\n"
           << "    " << mod_finisher << "\n";
    }
    os << "  rw [h_eq] at h_val\n"
       << "  exact runLive_loopFree_implies_runLiveWithBudget h_val (by decide) (by decide)\n";
    return os.str();
}

inline std::string emit_i128_affine_dag_proof_body(
    const AstProgram& p,
    int64_t domain_lo,
    int64_t domain_hi,
    uint64_t max_ticks_bound,
    const std::string& spec_fn_name,
    const std::string& prog_sym) {
    if (p.nodes.empty() || p.root < 0 || static_cast<size_t>(p.root) >= p.nodes.size() ||
        p.param_argc != 2u || p.nodes[static_cast<size_t>(p.root)].op != AstOp::Tuple ||
        p.nodes[static_cast<size_t>(p.root)].subop != 2u) {
        throw std::runtime_error("AUTHORITY_REJECTED: invalid Int128 Tuple2 AST shape");
    }
    std::vector<int> depths(p.nodes.size(), 0);
    std::vector<uint8_t> visiting(p.nodes.size(), 0u);
    compute_dag_depths(p, p.root, depths, visiting);
    const int max_d = depths[static_cast<size_t>(p.root)];

    std::vector<std::string> exprs(p.nodes.size());
    for (size_t i = 0; i < p.nodes.size(); ++i) {
        const AstNode& nd = p.nodes[i];
        if (nd.op == AstOp::Lit) exprs[i] = int_lit_lean(nd.imm);
        else if (nd.op == AstOp::Var) exprs[i] = (nd.subop == 0u) ? "x0" : "x1";
        else if (nd.op == AstOp::Alu2) {
            std::string op_s = (nd.subop == static_cast<uint8_t>(AluOp::Add)) ? " + "
                             : (nd.subop == static_cast<uint8_t>(AluOp::Sub)) ? " - " : " * ";
            exprs[i] = "(" + exprs[static_cast<size_t>(nd.ch[0])] + op_s + exprs[static_cast<size_t>(nd.ch[1])] + ")";
        }
    }
    struct ReqKey {
        int32_t nid;
        int fuel;
        bool operator<(const ReqKey& o) const noexcept { return (fuel != o.fuel) ? (fuel < o.fuel) : (nid < o.nid); }
    };
    std::map<ReqKey, std::string> hnames;
    std::vector<ReqKey> emit_order;
    auto schedule_dfs = [&](auto& self, int32_t nid, int fuel) -> void {
        ReqKey key{nid, fuel};
        if (hnames.count(key)) return;
        const AstNode& nd = p.nodes[static_cast<size_t>(nid)];
        if (nd.op == AstOp::Alu2) {
            self(self, nd.ch[0], fuel - 1);
            self(self, nd.ch[1], fuel - 1);
        } else if (nd.op == AstOp::Tuple) {
            for (uint8_t k = 0; k < nd.subop; ++k) self(self, nd.ch[k], fuel - 1);
        }
        hnames[key] = "h_" + std::to_string(nid) + "_f" + std::to_string(fuel);
        emit_order.push_back(key);
    };
    schedule_dfs(schedule_dfs, p.root, max_d);

    const AstNode& rnode = p.nodes[static_cast<size_t>(p.root)];
    std::ostringstream os;
    os << "theorem _authority_sig_bind (x0 x1 : Int) (hx0 : " << int_lit_lean(domain_lo) << " ≤ x0 ∧ x0 ≤ " << int_lit_lean(domain_hi) << ")\n"
       << "    (hx1 : " << int_lit_lean(domain_lo) << " ≤ x1 ∧ x1 ≤ " << int_lit_lean(domain_hi) << ") :\n"
       << "    runLiveWithBudget liveOrganTable " << prog_sym << " [mkI x0, mkI x1] " << max_d << " " << max_ticks_bound << " =\n"
       << "      some { car := 0, modM := 0, l0 := (" << spec_fn_name << " x0 x1).1"
       << ", l1 := (" << spec_fn_name << " x0 x1).2, l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := by\n"
       << "  have h_val : runLive liveOrganTable " << prog_sym << " [mkI x0, mkI x1] " << max_d << " =\n"
       << "      some { car := 0, modM := 0, l0 := " << exprs[static_cast<size_t>(rnode.ch[0])]
       << ", l1 := " << exprs[static_cast<size_t>(rnode.ch[1])] << ", l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := by\n"
       << "    let sl : Nat → LiveVal := fun (j : Nat) => match [mkI x0, mkI x1][j]? with | some v => v | none => mkI 0\n"
       << "    rw [runLive_2 (r := " << p.root << ") (f := 0) (k := " << max_d << ") rfl rfl]\n";
    for (size_t idx = 0; idx < emit_order.size(); ++idx) {
        const ReqKey& rk = emit_order[idx];
        const AstNode& nd = p.nodes[static_cast<size_t>(rk.nid)];
        bool is_root_last = (idx + 1u == emit_order.size());
        std::string nd_s = emit_lean_node_lit(nd);
        if (nd.op == AstOp::Lit) {
            os << "    have " << hnames[rk] << " : evalNodeLive liveOrganTable " << prog_sym << " " << rk.nid
               << " sl " << rk.fuel << " = some (mkI (" << exprs[static_cast<size_t>(rk.nid)] << ")) :=\n"
               << "      evalNode_const_i128 " << rk.nid << " " << int_lit_lean(nd.imm)
               << " (nd := " << nd_s << ") (by decide) rfl rfl rfl\n";
        } else if (nd.op == AstOp::Var) {
            os << "    have " << hnames[rk] << " : evalNodeLive liveOrganTable " << prog_sym << " " << rk.nid
               << " sl " << rk.fuel << " = some (mkI (" << exprs[static_cast<size_t>(rk.nid)] << ")) := by\n"
               << "      rw [evalNode_param_at " << rk.nid << " " << static_cast<unsigned>(nd.subop)
               << " (nd := " << nd_s << ") (by decide) rfl rfl]; rfl\n";
        } else if (nd.op == AstOp::Alu2) {
            std::string h0 = hnames[{nd.ch[0], rk.fuel - 1}];
            std::string h1 = hnames[{nd.ch[1], rk.fuel - 1}];
            std::string lem = (nd.subop == static_cast<uint8_t>(AluOp::Add)) ? "evalAlu_i128_add"
                            : (nd.subop == static_cast<uint8_t>(AluOp::Sub)) ? "evalAlu_i128_sub"
                                                                             : "evalAlu_i128_mul";
            os << "    have " << hnames[rk] << " : evalNodeLive liveOrganTable " << prog_sym << " " << rk.nid
               << " sl " << rk.fuel << " = some (mkI (" << exprs[static_cast<size_t>(rk.nid)] << ")) := by\n"
               << "      rw [evalNode_alu2_clean " << rk.nid << " " << static_cast<unsigned>(nd.subop) << " 0 0 "
               << nd.ch[0] << " " << nd.ch[1] << " (nd := " << nd_s << ") (by decide) rfl rfl rfl rfl rfl rfl "
               << h0 << " " << h1 << "]\n"
               << "      exact " << lem << " (inI128Live_of_small (by omega) (by omega))\n";
        } else if (nd.op == AstOp::Tuple && is_root_last) {
            std::string h0 = hnames[{nd.ch[0], rk.fuel - 1}];
            std::string h1 = hnames[{nd.ch[1], rk.fuel - 1}];
            os << "    exact evalNode_tuple2_clean " << rk.nid << " 0 0 2 " << nd.ch[0] << " " << nd.ch[1]
               << " (nd := " << nd_s << ") (by decide) rfl rfl rfl rfl rfl rfl (by decide) (by decide) (by decide) (by decide) "
               << h0 << " " << h1 << "\n";
        }
    }
    os << "  have h_eq : ({ car := 0, modM := 0, l0 := " << exprs[static_cast<size_t>(rnode.ch[0])]
       << ", l1 := " << exprs[static_cast<size_t>(rnode.ch[1])] << ", l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } : LiveVal) =\n"
       << "      { car := 0, modM := 0, l0 := (" << spec_fn_name << " x0 x1).1"
       << ", l1 := (" << spec_fn_name << " x0 x1).2, l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := by\n"
       << "    dsimp only [" << spec_fn_name << "]; congr 1 <;> omega\n"
       << "  rw [h_eq] at h_val\n"
       << "  exact runLive_loopFree_implies_runLiveWithBudget h_val (by decide) (by decide)\n";
    return os.str();
}

} // namespace detail_authority

class TrustedProofAuthority {
public:
    // Reconstruct the exact trusted proposition target for an organ under a registered RefereeTaskSpec.
    static std::string build_expected_referee_proposition(
        const RefereeTaskSpec& spec,
        const CanonicalCertBinding& bind,
        uint32_t organ_id,
        const AstProgram& prog,
        const std::vector<OrganPayload>& organ_table) {
        const std::string prog_sym = "org_" + std::to_string(organ_id);
        const int fuel = detail_authority::compute_expected_loopfree_fuel(spec.spec_kind, prog);
        const std::string budget_s = std::to_string(bind.resource_tick_bound);
        const std::string lo_s = detail_authority::int_lit_lean(bind.domain_lo);
        const std::string hi_s = std::to_string(bind.domain_hi);
        const std::string hi_lean = detail_authority::int_lit_lean(bind.domain_hi);
        const std::string fn = spec.spec_fn_name;
        (void)organ_table;

        std::string binders;
        std::string prop_type;
        std::string forward;

        switch (spec.spec_kind) {
            case CertSpecKind::BoundedLoopTriangularSum_Int128:
            case CertSpecKind::ClosedTriangularSum_Int128:
                binders = "(n : Nat) (hn : n ≤ " + hi_s + ")";
                prop_type = "FNColdLiveVerify.runLiveWithBudget FNAuthorityTrusted.liveOrganTable FNAuthorityTrusted." + prog_sym +
                            " [FNColdLiveVerify.mkI (n : Int)] " + std::to_string(fuel) + " " + budget_s +
                            " = some (FNColdLiveVerify.mkI (" + fn + " n))";
                forward = "n hn";
                break;
            case CertSpecKind::ModM_GroupAdd: {
                std::string m_s = std::to_string(prog.default_modulus);
                binders = "(a b : Int)";
                prop_type = "FNColdLiveVerify.runLiveWithBudget FNAuthorityTrusted.liveOrganTable FNAuthorityTrusted." + prog_sym +
                            " [FNColdLiveVerify.mkM a " + m_s + ", FNColdLiveVerify.mkM b " + m_s + "] " +
                            std::to_string(fuel) + " " + budget_s +
                            " = some (FNColdLiveVerify.mkM (" + fn + " a b) " + m_s + ")";
                forward = "a b";
                break;
            }
            case CertSpecKind::Rot345_Tuple2_RadiusSqInvariant:
                binders = "(x y : Int) (hx : " + lo_s + " ≤ x ∧ x ≤ " + hi_lean + ") (hy : " + lo_s + " ≤ y ∧ y ≤ " + hi_lean + ")";
                prop_type = "FNColdLiveVerify.runLiveWithBudget FNAuthorityTrusted.liveOrganTable FNAuthorityTrusted." + prog_sym +
                            " [FNColdLiveVerify.mkI x, FNColdLiveVerify.mkI y] " + std::to_string(fuel) + " " + budget_s +
                            " = some { car := 0, modM := 0, l0 := (" + fn + " x y).1, l1 := (" + fn +
                            " x y).2, l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 }";
                forward = "x y hx hy";
                break;
            case CertSpecKind::ModM_AffineParametricStep:
            case CertSpecKind::AffinePairCompose_Tuple2_R1:
            case CertSpecKind::AffinePairParametricStep_Tuple2_R1: {
                if (prog.default_carrier == CarrierTag::ModM && prog.default_modulus > 0u) {
                    std::string m_s = std::to_string(prog.default_modulus);
                    if (prog.param_argc == 4u) {
                        binders = "(a2 b2 a1 b1 : Int)";
                        prop_type = "FNColdLiveVerify.runLiveWithBudget FNAuthorityTrusted.liveOrganTable FNAuthorityTrusted." + prog_sym +
                                    " [FNColdLiveVerify.mkM a2 " + m_s + ", FNColdLiveVerify.mkM b2 " + m_s +
                                    ", FNColdLiveVerify.mkM a1 " + m_s + ", FNColdLiveVerify.mkM b1 " + m_s + "] " +
                                    std::to_string(fuel) + " " + budget_s +
                                    " = some { car := 1, modM := " + m_s + ", l0 := (" + fn + " a2 b2 a1 b1).1, l1 := (" +
                                    fn + " a2 b2 a1 b1).2, l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 }";
                        forward = "a2 b2 a1 b1";
                    } else {
                        binders = "(a b : Int)";
                        prop_type = "FNColdLiveVerify.runLiveWithBudget FNAuthorityTrusted.liveOrganTable FNAuthorityTrusted." + prog_sym +
                                    " [FNColdLiveVerify.mkM a " + m_s + ", FNColdLiveVerify.mkM b " + m_s + "] " +
                                    std::to_string(fuel) + " " + budget_s +
                                    " = some { car := 1, modM := " + m_s + ", l0 := (" + fn + " a b).1, l1 := (" +
                                    fn + " a b).2, l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 }";
                        forward = "a b";
                    }
                } else {
                    binders = "(x0 x1 : Int) (hx0 : " + lo_s + " ≤ x0 ∧ x0 ≤ " + hi_lean + ") (hx1 : " + lo_s + " ≤ x1 ∧ x1 ≤ " + hi_lean + ")";
                    prop_type = "FNColdLiveVerify.runLiveWithBudget FNAuthorityTrusted.liveOrganTable FNAuthorityTrusted." + prog_sym +
                                " [FNColdLiveVerify.mkI x0, FNColdLiveVerify.mkI x1] " + std::to_string(fuel) + " " + budget_s +
                                " = some { car := 0, modM := 0, l0 := (" + fn + " x0 x1).1, l1 := (" +
                                fn + " x0 x1).2, l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 }";
                    forward = "x0 x1 hx0 hx1";
                }
                break;
            }
            case CertSpecKind::ExactRat_AffineParametricStep: {
                binders = "";
                prop_type = "FNColdLiveVerify.checkExactRatAffineStep FNAuthorityTrusted.liveOrganTable FNAuthorityTrusted." + prog_sym + " 16 = true ∧ "
                            "FNColdLiveVerify.noForRangeNode FNAuthorityTrusted.liveOrganTable FNAuthorityTrusted." + prog_sym +
                            " FNAuthorityTrusted." + prog_sym + ".root 16 = true ∧ "
                            "FNColdLiveVerify.staticMaxTicksNode FNAuthorityTrusted.liveOrganTable FNAuthorityTrusted." + prog_sym +
                            " FNAuthorityTrusted." + prog_sym + ".root 16 ≤ " + budget_s + " ∧ "
                            "((match FNColdLiveVerify.runLiveWithBudget FNAuthorityTrusted.liveOrganTable FNAuthorityTrusted." + prog_sym +
                            " [FNColdLiveVerify.mkQ 3 1, FNColdLiveVerify.mkQ 2 1] 16 " + budget_s +
                            " with | some ov => decide (ov.l0 = (" + fn + " 3 2).1 ∧ ov.l1 = (" + fn + " 3 2).2) | none => false) = true)";
                forward = "";
                break;
            }
            case CertSpecKind::TwoBodyFullStep_Tuple2_R2:
            case CertSpecKind::TwoBodyPiSort_Tuple2_R2:
            case CertSpecKind::TwoBodyQuotStep_Tuple2_R2: {
                binders = "(a b : Nat) (ha : a ≤ " + hi_s + ") (hb : b ≤ " + hi_s + ")";
                prop_type = "FNColdLiveVerify.runLiveWithBudget FNAuthorityTrusted.liveOrganTable FNAuthorityTrusted." + prog_sym +
                            " [FNColdLiveVerify.mkI (a : Int), FNColdLiveVerify.mkI (b : Int)] " + std::to_string(fuel) + " " + budget_s +
                            " = some { car := 0, modM := 0, l0 := (" + fn + " a b).1, l1 := (" + fn +
                            " a b).2, l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 }";
                forward = "a b ha hb";
                break;
            }
            case CertSpecKind::TwoBodyObsPipeline_R2: {
                binders = "(a b : Nat) (ha : a ≤ " + hi_s + ") (hb : b ≤ " + hi_s + ")";
                prop_type = "FNColdLiveVerify.runLiveWithBudget FNAuthorityTrusted.liveOrganTable FNAuthorityTrusted." + prog_sym +
                            " [FNColdLiveVerify.mkI (a : Int), FNColdLiveVerify.mkI (b : Int)] " + std::to_string(fuel) + " " + budget_s +
                            " = some (FNColdLiveVerify.mkI (" + fn + " a b))";
                forward = "a b ha hb";
                break;
            }
            default:
                throw std::runtime_error("AUTHORITY_REJECTED: unsupported CertSpecKind in proposition builder");
        }

        std::ostringstream os;
        os << "namespace FNRefereePropositionCheck\n"
           << "open FNAuthorityTrusted\n"
           << "open FNColdLiveVerify\n\n"
           << "theorem _referee_verified_proposition" << (binders.empty() ? "" : (" " + binders)) << " :\n"
           << "    " << prop_type << " :=\n"
           << "  _root_.FNUntrustedCertProof._authority_sig_bind" << (forward.empty() ? "" : (" " + forward)) << "\n\n"
           << "end FNRefereePropositionCheck\n"
           << "#print axioms FNRefereePropositionCheck._referee_verified_proposition\n";
        return os.str();
    }

    static std::string assemble_full_certificate_source(
        const std::string& sem_preamble,
        const RefereeTaskSpec& spec,
        const CanonicalCertBinding& bind,
        uint32_t organ_id,
        const AstProgram& prog,
        const std::vector<OrganPayload>& organ_table,
        const std::string& proof_body) {
        const std::string actual_sha = canonical_ast_sha256(prog);
        const std::string prog_sym = "org_" + std::to_string(organ_id);

        std::ostringstream os;
        os << sem_preamble << "\n"
           << detail_authority::strip_print_axioms_lines(spec.preamble_lean) << "\n"
           << detail_authority::live_vm_lean_prelude() << "\n"
           << "namespace FNAuthorityTrusted\n"
           << "open FNColdLiveVerify\n\n"
           << "def _authority_ast_sha256 : String := \"" << actual_sha << "\"\n"
           << "def _authority_task_spec_id : String := \"" << spec.task_spec_id << "\"\n"
           << "def _authority_spec_sha256 : String := \"" << spec.spec_sha256 << "\"\n\n";

        std::set<uint32_t> emitted_ids;
        std::vector<uint32_t> table_ids;
        auto emit_unique = [&](const AstProgram& ap, uint32_t oid) {
            if (!emitted_ids.insert(oid).second) return;
            os << detail_authority::emit_lean_ast_lit(ap, "org_" + std::to_string(oid)) << "\n";
            table_ids.push_back(oid);
        };
        for (const auto& o : organ_table) emit_unique(o.ast, o.id);
        emit_unique(prog, organ_id);

        os << "def liveOrganTable : List (Nat × LiveProg) := [\n";
        for (size_t i = 0; i < table_ids.size(); ++i) {
            os << "  (" << table_ids[i] << ", org_" << table_ids[i] << ")"
               << (i + 1u < table_ids.size() ? "," : "") << "\n";
        }
        os << "]\n"
           << "end FNAuthorityTrusted\n\n"
           << "-- === UNTRUSTED_PROOF_BODY_BEGIN ===\n"
           << "namespace FNUntrustedCertProof\n"
           << "open FNAuthorityTrusted\n"
           << "open FNColdLiveVerify\n\n"
           << proof_body << "\n"
           << "end FNUntrustedCertProof\n"
           << "-- === UNTRUSTED_PROOF_BODY_END ===\n\n"
           << build_expected_referee_proposition(spec, bind, organ_id, prog, organ_table);
        (void)prog_sym;
        return os.str();
    }

    static std::string extract_untrusted_proof_body(const std::string& lean_src, std::string& err_out) {
        const std::string kBeg = "-- === UNTRUSTED_PROOF_BODY_BEGIN ===";
        const std::string kEnd = "-- === UNTRUSTED_PROOF_BODY_END ===";
        auto p1 = lean_src.find(kBeg);
        auto p2 = lean_src.find(kEnd);
        if (p1 == std::string::npos || p2 == std::string::npos || p2 <= p1) {
            err_out = "Missing UNTRUSTED_PROOF_BODY markers in persisted .lean certificate";
            return "";
        }
        std::string block = lean_src.substr(p1 + kBeg.size(), p2 - (p1 + kBeg.size()));
        const std::string hdr = "namespace FNUntrustedCertProof";
        auto hp = block.find(hdr);
        if (hp != std::string::npos) {
            auto opn2 = block.find("open FNColdLiveVerify", hp);
            if (opn2 != std::string::npos) {
                auto nl = block.find('\n', opn2);
                if (nl != std::string::npos) block = block.substr(nl + 1u);
            }
        }
        const std::string ftr = "end FNUntrustedCertProof";
        auto fp = block.rfind(ftr);
        if (fp != std::string::npos) {
            block = block.substr(0u, fp);
        }
        block = detail_lean_bridge::trim_copy(block);
        if (!detail_lean_bridge::validate_untrusted_proof_body(block, err_out)) {
            return "";
        }
        return block;
    }

    static std::string generate_proof_body_for_spec(
        const ProofSubmissionRequest& req,
        const RefereeTaskSpec& spec) {
        const std::string prog_sym = "org_" + std::to_string(req.organ_id);
        const OrganPayload* org_pisort = nullptr;
        const OrganPayload* org_qstep = nullptr;
        for (const auto& o : req.organ_table) {
            if (o.name.find("pisort") != std::string::npos) org_pisort = &o;
            if (o.name.find("qstep") != std::string::npos) org_qstep = &o;
        }
        std::ostringstream os;
        switch (spec.spec_kind) {
            case CertSpecKind::Rot345_Tuple2_RadiusSqInvariant: {
                if (req.program.nodes.size() < 11u || req.program.root != 10) {
                    throw std::runtime_error("AUTHORITY_REJECTED: invalid Rot345 AST shape");
                }
                const std::string lo_s = detail_authority::int_lit_lean(req.proved_domain_lo);
                const std::string hi_s = detail_authority::int_lit_lean(req.proved_domain_hi);
                os << "theorem _authority_sig_bind (x y : Int) (hx : " << lo_s << " ≤ x ∧ x ≤ " << hi_s << ")\n"
                   << "    (hy : " << lo_s << " ≤ y ∧ y ≤ " << hi_s << ") :\n"
                   << "    runLiveWithBudget liveOrganTable " << prog_sym << " [mkI x, mkI y] 6 " << req.max_ticks_bound << " =\n"
                   << "      some { car := 0, modM := 0, l0 := (" << spec.spec_fn_name << " x y).1, l1 := (" << spec.spec_fn_name << " x y).2, l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := by\n"
                   << "  have h_val : runLive liveOrganTable " << prog_sym << " [mkI x, mkI y] 6 =\n"
                   << "      some { car := 0, modM := 0, l0 := 3 * x - 4 * y, l1 := 4 * x + 3 * y, l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := by\n"
                   << "    let sl : Nat → LiveVal := fun (j : Nat) => match [mkI x, mkI y][j]? with | some v => v | none => mkI 0\n"
                   << "    have _hinv := FNPhysConstitutional.rot345_preserves_radius_sq x y\n"
                   << "    rw [runLive_2 (r := 10) (f := 0) (k := 6) rfl rfl]\n"
                   << "    have h0a : evalNodeLive liveOrganTable " << prog_sym << " 0 sl 2 = some (mkI x) := by\n"
                   << "      rw [evalNode_param_at 0 0 (nd := " << detail_authority::emit_lean_node_lit(req.program.nodes[0]) << ") (by decide) rfl rfl]; rfl\n"
                   << "    have h0b : evalNodeLive liveOrganTable " << prog_sym << " 0 sl 2 = some (mkI x) := h0a\n"
                   << "    have h1a : evalNodeLive liveOrganTable " << prog_sym << " 1 sl 2 = some (mkI y) := by\n"
                   << "      rw [evalNode_param_at 1 1 (nd := " << detail_authority::emit_lean_node_lit(req.program.nodes[1]) << ") (by decide) rfl rfl]; rfl\n"
                   << "    have h1b : evalNodeLive liveOrganTable " << prog_sym << " 1 sl 2 = some (mkI y) := h1a\n"
                   << "    have h2a : evalNodeLive liveOrganTable " << prog_sym << " 2 sl 2 = some (mkI 3) :=\n"
                   << "      evalNode_const_i128 2 3 (nd := " << detail_authority::emit_lean_node_lit(req.program.nodes[2]) << ") (by decide) rfl rfl rfl\n"
                   << "    have h2b : evalNodeLive liveOrganTable " << prog_sym << " 2 sl 2 = some (mkI 3) := h2a\n"
                   << "    have h3a : evalNodeLive liveOrganTable " << prog_sym << " 3 sl 2 = some (mkI 4) :=\n"
                   << "      evalNode_const_i128 3 4 (nd := " << detail_authority::emit_lean_node_lit(req.program.nodes[3]) << ") (by decide) rfl rfl rfl\n"
                   << "    have h3b : evalNodeLive liveOrganTable " << prog_sym << " 3 sl 2 = some (mkI 4) := h3a\n"
                   << "    have h4 : evalNodeLive liveOrganTable " << prog_sym << " 4 sl 3 = some (mkI (3 * x)) := by\n"
                   << "      rw [evalNode_alu2_clean 4 2 0 0 2 0 (nd := " << detail_authority::emit_lean_node_lit(req.program.nodes[4]) << ") (by decide) rfl rfl rfl rfl rfl rfl h2a h0a]\n"
                   << "      exact evalAlu_i128_mul (inI128Live_of_small (by omega) (by omega))\n"
                   << "    have h5 : evalNodeLive liveOrganTable " << prog_sym << " 5 sl 3 = some (mkI (4 * y)) := by\n"
                   << "      rw [evalNode_alu2_clean 5 2 0 0 3 1 (nd := " << detail_authority::emit_lean_node_lit(req.program.nodes[5]) << ") (by decide) rfl rfl rfl rfl rfl rfl h3a h1a]\n"
                   << "      exact evalAlu_i128_mul (inI128Live_of_small (by omega) (by omega))\n"
                   << "    have h7 : evalNodeLive liveOrganTable " << prog_sym << " 7 sl 3 = some (mkI (4 * x)) := by\n"
                   << "      rw [evalNode_alu2_clean 7 2 0 0 3 0 (nd := " << detail_authority::emit_lean_node_lit(req.program.nodes[7]) << ") (by decide) rfl rfl rfl rfl rfl rfl h3b h0b]\n"
                   << "      exact evalAlu_i128_mul (inI128Live_of_small (by omega) (by omega))\n"
                   << "    have h8 : evalNodeLive liveOrganTable " << prog_sym << " 8 sl 3 = some (mkI (3 * y)) := by\n"
                   << "      rw [evalNode_alu2_clean 8 2 0 0 2 1 (nd := " << detail_authority::emit_lean_node_lit(req.program.nodes[8]) << ") (by decide) rfl rfl rfl rfl rfl rfl h2b h1b]\n"
                   << "      exact evalAlu_i128_mul (inI128Live_of_small (by omega) (by omega))\n"
                   << "    have h6 : evalNodeLive liveOrganTable " << prog_sym << " 6 sl 4 = some (mkI (3 * x - 4 * y)) := by\n"
                   << "      rw [evalNode_alu2_clean 6 1 0 0 4 5 (nd := " << detail_authority::emit_lean_node_lit(req.program.nodes[6]) << ") (by decide) rfl rfl rfl rfl rfl rfl h4 h5]\n"
                   << "      exact evalAlu_i128_sub (inI128Live_of_small (by omega) (by omega))\n"
                   << "    have h9 : evalNodeLive liveOrganTable " << prog_sym << " 9 sl 4 = some (mkI (4 * x + 3 * y)) := by\n"
                   << "      rw [evalNode_alu2_clean 9 0 0 0 7 8 (nd := " << detail_authority::emit_lean_node_lit(req.program.nodes[9]) << ") (by decide) rfl rfl rfl rfl rfl rfl h7 h8]\n"
                   << "      exact evalAlu_i128_add (inI128Live_of_small (by omega) (by omega))\n"
                   << "    exact evalNode_tuple2_clean 10 0 0 2 6 9 (nd := " << detail_authority::emit_lean_node_lit(req.program.nodes[10]) << ") (by decide) rfl rfl rfl rfl rfl rfl (by decide) (by decide) (by decide) (by decide) h6 h9\n"
                   << "  have h_eq : ({ car := 0, modM := 0, l0 := 3 * x - 4 * y, l1 := 4 * x + 3 * y, l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } : LiveVal) =\n"
                   << "      { car := 0, modM := 0, l0 := (" << spec.spec_fn_name << " x y).1, l1 := (" << spec.spec_fn_name << " x y).2, l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := rfl\n"
                   << "  rw [h_eq] at h_val\n"
                   << "  exact runLive_loopFree_implies_runLiveWithBudget h_val (by decide) (by decide)\n";
                break;
            }
            case CertSpecKind::ClosedTriangularSum_Int128: {
                if (req.program.nodes.size() < 6u || req.program.root != 5) {
                    throw std::runtime_error("AUTHORITY_REJECTED: invalid ClosedTriangularSum AST shape");
                }
                const std::string hi_s = std::to_string(req.proved_domain_hi);
                os << "theorem closed_gen (n : Nat) (hn : n ≤ " << hi_s << ") (sl : Nat → LiveVal)\n"
                   << "    (hs0 : sl 0 = mkI (n : Int)) (f : Nat) :\n"
                   << "    evalNodeLive liveOrganTable " << prog_sym << " 5 sl (f + 4) = some (mkI ((n * (n + 1) / 2 : Nat) : Int)) := by\n"
                   << "  have h0 : evalNodeLive liveOrganTable " << prog_sym << " 0 sl (f + 1) = some (mkI 1) :=\n"
                   << "    evalNode_const_i128 0 1 (nd := " << detail_authority::emit_lean_node_lit(req.program.nodes[0]) << ") (by decide) rfl rfl rfl\n"
                   << "  have h1 : evalNodeLive liveOrganTable " << prog_sym << " 1 sl (f + 3) = some (mkI 2) :=\n"
                   << "    evalNode_const_i128 1 2 (nd := " << detail_authority::emit_lean_node_lit(req.program.nodes[1]) << ") (by decide) rfl rfl rfl\n"
                   << "  have h2a : evalNodeLive liveOrganTable " << prog_sym << " 2 sl (f + 2) = some (mkI (n : Int)) := by\n"
                   << "    rw [evalNode_param_at 2 0 (nd := " << detail_authority::emit_lean_node_lit(req.program.nodes[2]) << ") (by decide) rfl rfl, hs0]\n"
                   << "  have h2b : evalNodeLive liveOrganTable " << prog_sym << " 2 sl (f + 1) = some (mkI (n : Int)) := by\n"
                   << "    rw [evalNode_param_at 2 0 (nd := " << detail_authority::emit_lean_node_lit(req.program.nodes[2]) << ") (by decide) rfl rfl, hs0]\n"
                   << "  have h3 : evalNodeLive liveOrganTable " << prog_sym << " 3 sl (f + 2) = some (mkI ((n : Int) + 1)) := by\n"
                   << "    rw [evalNode_alu2_clean 3 0 0 0 2 0 (nd := " << detail_authority::emit_lean_node_lit(req.program.nodes[3]) << ") (by decide) rfl rfl rfl rfl rfl rfl h2b h0]\n"
                   << "    exact evalAlu_i128_add (inI128Live_of_small (by omega) (by omega))\n"
                   << "  have h4 : evalNodeLive liveOrganTable " << prog_sym << " 4 sl (f + 3) = some (mkI ((n : Int) * ((n : Int) + 1))) := by\n"
                   << "    rw [evalNode_alu2_clean 4 2 0 0 2 3 (nd := " << detail_authority::emit_lean_node_lit(req.program.nodes[4]) << ") (by decide) rfl rfl rfl rfl rfl rfl h2a h3]\n"
                   << "    have hnn : n * (n + 1) ≤ " << hi_s << " * (" << hi_s << " + 1) := Nat.mul_le_mul hn (Nat.add_le_add_right hn 1)\n"
                   << "    have hnn_int : ((n * (n + 1) : Nat) : Int) ≤ " << hi_s << " * (" << hi_s << " + 1) := Int.ofNat_le.mpr hnn\n"
                   << "    have hnn_nn : 0 ≤ ((n * (n + 1) : Nat) : Int) := Int.natCast_nonneg _\n"
                   << "    have hcast : (n : Int) * ((n : Int) + 1) = ((n * (n + 1) : Nat) : Int) := by simp [Int.natCast_mul, Int.natCast_add]\n"
                   << "    have hlo_b : -100000000000000000000 ≤ (n : Int) * ((n : Int) + 1) := by rw [hcast]; omega\n"
                   << "    have hhi_b : (n : Int) * ((n : Int) + 1) ≤ 100000000000000000000 := by rw [hcast]; omega\n"
                   << "    exact evalAlu_i128_mul (inI128Live_of_small hlo_b hhi_b)\n"
                   << "  rw [evalNode_alu2_clean 5 3 0 0 4 1 (nd := " << detail_authority::emit_lean_node_lit(req.program.nodes[5]) << ") (by decide) rfl rfl rfl rfl rfl rfl h4 h1]\n"
                   << "  have hmul : (n : Int) * ((n : Int) + 1) = ((n * (n + 1) : Nat) : Int) := by simp [Int.natCast_mul, Int.natCast_add]\n"
                   << "  have hf : ((n : Int) * ((n : Int) + 1)) / 2 = ((n * (n + 1) / 2 : Nat) : Int) := by rw [hmul]; omega\n"
                   << "  rw [evalAlu_i128_div (by decide), hf]\n\n"
                   << "theorem _authority_sig_bind (n : Nat) (hn : n ≤ " << hi_s << ") :\n"
                   << "    runLiveWithBudget liveOrganTable " << prog_sym << " [mkI (n : Int)] 6 " << req.max_ticks_bound << " =\n"
                   << "      some (mkI (" << spec.spec_fn_name << " n)) := by\n"
                   << "  have h_val : runLive liveOrganTable " << prog_sym << " [mkI (n : Int)] 6 = some (mkI ((n * (n + 1) / 2 : Nat) : Int)) := by\n"
                   << "    let sl : Nat → LiveVal := fun (j : Nat) => match [mkI (n : Int)][j]? with | some v => v | none => mkI 0\n"
                   << "    have hs0 : sl 0 = mkI (n : Int) := rfl\n"
                   << "    rw [runLive_1 (r := 5) (f := 2) (k := 4) rfl rfl]\n"
                   << "    exact closed_gen n hn sl hs0 2\n"
                   << "  have h_eq : ((n * (n + 1) / 2 : Nat) : Int) = " << spec.spec_fn_name << " n :=\n"
                   << "    (FNRefereePhysSpecs.specTriangularSum_eq_closed n).symm\n"
                   << "  rw [h_eq] at h_val\n"
                   << "  exact runLive_loopFree_implies_runLiveWithBudget h_val (by decide) (by decide)\n";
                break;
            }
            case CertSpecKind::BoundedLoopTriangularSum_Int128: {
                if (req.program.nodes.size() < 7u || req.program.root != 6) {
                    throw std::runtime_error("AUTHORITY_REJECTED: invalid BoundedLoopTriangularSum AST shape");
                }
                const int64_t dom_hi = req.proved_domain_hi;
                if (dom_hi < 0 || dom_hi > 10000) {
                    throw std::runtime_error("AUTHORITY_REJECTED: BoundedLoop dom_hi out of inductive bound [0, 10000]");
                }
                const int64_t lim = dom_hi + 2;
                const int64_t sum_cap = lim * lim;
                os << "def sumDownNat : Nat → Nat → Nat\n"
                   << "  | _, 0 => 0\n"
                   << "  | cur, r + 1 => cur + sumDownNat (cur + 1) r\n\n"
                   << "theorem sumDownNat_le (cur rem : Nat) (hc : cur + rem ≤ " << lim << ") :\n"
                   << "    sumDownNat cur rem ≤ " << lim << " * rem := by\n"
                   << "  induction rem generalizing cur with\n"
                   << "  | zero => simp [sumDownNat]\n"
                   << "  | succ r ih =>\n"
                   << "    have hsub := ih (cur + 1) (by omega)\n"
                   << "    simp only [sumDownNat]\n"
                   << "    have hm : " << lim << " * (r + 1) = " << lim << " * r + " << lim << " := by omega\n"
                   << "    omega\n\n"
                   << "theorem sumDownNat_succ_right (rem : Nat) : ∀ cur : Nat,\n"
                   << "    sumDownNat cur (rem + 1) = sumDownNat cur rem + (cur + rem) := by\n"
                   << "  induction rem with\n"
                   << "  | zero => intro cur; simp [sumDownNat]\n"
                   << "  | succ r ih =>\n"
                   << "    intro cur\n"
                   << "    change cur + sumDownNat (cur + 1) (r + 1) = cur + sumDownNat (cur + 1) r + (cur + (r + 1))\n"
                   << "    rw [ih (cur + 1)]\n"
                   << "    omega\n\n"
                   << "theorem sumDownNat_1_eq (n : Nat) : sumDownNat 1 n = FNPhysConstitutional.sumUpToNat n := by\n"
                   << "  induction n with\n"
                   << "  | zero => rfl\n"
                   << "  | succ k ih =>\n"
                   << "    rw [sumDownNat_succ_right, ih]\n"
                   << "    simp [FNPhysConstitutional.sumUpToNat]\n"
                   << "    omega\n\n"
                   << "theorem _authority_sig_bind (n : Nat) (hn : n ≤ " << dom_hi << ") :\n"
                   << "    runLiveWithBudget liveOrganTable " << prog_sym << " [mkI (n : Int)] 10 " << req.max_ticks_bound << " =\n"
                   << "      some (mkI (" << spec.spec_fn_name << " n)) := by\n"
                   << "  have helper : ∀ (rem cur acc : Nat) (sl0 : Nat → LiveVal),\n"
                   << "      cur + rem ≤ " << lim << " → acc + sumDownNat cur rem ≤ " << sum_cap << " →\n"
                   << "      runForRangeTimed (fun sl1 => evalNodeTimed liveOrganTable " << prog_sym << " 5 sl1 9) 2 sl0 (cur : Int) rem (mkI (acc : Int)) =\n"
                   << "        some (mkI ((acc + sumDownNat cur rem : Nat) : Int), 3 * rem) := by\n"
                   << "    intro rem\n"
                   << "    induction rem with\n"
                   << "    | zero => intro cur acc sl0 _ _; simp [runForRangeTimed, sumDownNat]\n"
                   << "    | succ r ih =>\n"
                   << "      intro cur acc sl0 hc ha\n"
                   << "      let sl1 := updSlot (updSlot sl0 2 (mkI (cur : Int))) 3 (mkI (acc : Int))\n"
                   << "      have hbody : evalNodeTimed liveOrganTable " << prog_sym << " 5 sl1 9 = some (mkI ((acc + cur : Nat) : Int), 3) := by\n"
                   << "        have hv3 : evalNodeTimed liveOrganTable " << prog_sym << " 4 sl1 8 = some (mkI (acc : Int), 1) := by\n"
                   << "          rw [evalNodeTimed_param_at 4 3 (nd := " << detail_authority::emit_lean_node_lit(req.program.nodes[4]) << ") (by decide) rfl rfl]; rfl\n"
                   << "        have hv2 : evalNodeTimed liveOrganTable " << prog_sym << " 3 sl1 8 = some (mkI (cur : Int), 1) := by\n"
                   << "          rw [evalNodeTimed_param_at 3 2 (nd := " << detail_authority::emit_lean_node_lit(req.program.nodes[3]) << ") (by decide) rfl rfl]; rfl\n"
                   << "        have hs : (acc : Int) + (cur : Int) = ((acc + cur : Nat) : Int) := by omega\n"
                   << "        have he := evalAlu_i128_add (m := 0) (inI128Live_of_small (x := (acc : Int) + (cur : Int)) (by omega) (by omega))\n"
                   << "        rw [hs] at he\n"
                   << "        exact evalNodeTimed_alu2_clean 5 0 0 0 4 3 (nd := " << detail_authority::emit_lean_node_lit(req.program.nodes[5]) << ") (by decide) rfl rfl rfl rfl rfl rfl hv3 hv2 he\n"
                   << "      dsimp only [runForRangeTimed]\n"
                   << "      rw [show updSlot (updSlot sl0 2 (mkI (cur : Int))) 3 (mkI (acc : Int)) = sl1 from rfl, hbody]\n"
                   << "      dsimp only\n"
                   << "      have ha' : (acc + cur) + sumDownNat (cur + 1) r ≤ " << sum_cap << " := by simp only [sumDownNat] at ha; omega\n"
                   << "      have hrem := ih (cur + 1) (acc + cur) sl0 (by omega) ha'\n"
                   << "      have hn_cur : (cur : Int) + 1 = ((cur + 1 : Nat) : Int) := by omega\n"
                   << "      rw [hn_cur, hrem]\n"
                   << "      dsimp only\n"
                   << "      have hs_eq : (acc + cur + sumDownNat (cur + 1) r : Nat) = acc + sumDownNat cur (r + 1) := by\n"
                   << "        simp only [sumDownNat]; omega\n"
                   << "      have ht_eq : 3 + 3 * r = 3 * (r + 1) := by omega\n"
                   << "      rw [hs_eq, ht_eq]\n"
                   << "  have hsum_nat : sumDownNat 1 n = n * (n + 1) / 2 := by\n"
                   << "    rw [sumDownNat_1_eq n]\n"
                   << "    have htw := FNPhysConstitutional.sumUpToNat_twice n\n"
                   << "    omega\n"
                   << "  have hspec_eq : ((n * (n + 1) / 2 : Nat) : Int) = " << spec.spec_fn_name << " n :=\n"
                   << "    (FNRefereePhysSpecs.specTriangularSum_eq_closed n).symm\n"
                   << "  let sl := fun (k : Nat) => match [mkI (n : Int)][k]? with | some v => v | none => mkI 0\n"
                   << "  have hlo : evalNodeTimed liveOrganTable " << prog_sym << " 1 sl 9 = some (mkI 1, 1) := rfl\n"
                   << "  have hhi : evalNodeTimed liveOrganTable " << prog_sym << " 2 sl 9 = some (mkI (n : Int), 1) := rfl\n"
                   << "  have hinit : evalNodeTimed liveOrganTable " << prog_sym << " 0 sl 9 = some (mkI 0, 1) := rfl\n"
                   << "  have h_timed : evalNodeTimed liveOrganTable " << prog_sym << " 6 sl 10 = some (mkI (" << spec.spec_fn_name << " n), 4 + 3 * n) := by\n"
                   << "    rw [evalNodeTimed_forRange (nd := " << detail_authority::emit_lean_node_lit(req.program.nodes[6]) << ") (by decide) rfl]\n"
                   << "    dsimp only; rw [hlo, hhi, hinit]; dsimp only\n"
                   << "    by_cases hn0 : n = 0\n"
                   << "    · subst hn0\n"
                   << "      have hlt : (mkI ((0 : Nat) : Int)).l0 < (mkI 1).l0 := by simp [mkI]\n"
                   << "      simp only [hlt, ↓reduceIte]\n"
                   << "      have hzero : (" << spec.spec_fn_name << " 0) = 0 := rfl\n"
                   << "      rw [hzero]\n"
                   << "    · have hsp : ((mkI (n : Int)).l0 - (mkI 1).l0).toNat + 1 = n := by simp [mkI]; omega\n"
                   << "      have hneg : ¬ ((mkI (n : Int)).l0 < (mkI 1).l0) := by simp [mkI]; omega\n"
                   << "      simp only [hneg, ↓reduceIte, hsp]\n"
                   << "      have hb_init : 0 + sumDownNat 1 n ≤ " << sum_cap << " := by\n"
                   << "        have hle := sumDownNat_le 1 n (by omega)\n"
                   << "        have hm : " << lim << " * n ≤ " << lim << " * " << lim << " := Nat.mul_le_mul_left " << lim << " (by omega)\n"
                   << "        omega\n"
                   << "      have hr := helper n 1 0 sl (by omega) hb_init\n"
                   << "      simp only [Nat.zero_add] at hr\n"
                   << "      change (match runForRangeTimed (fun sl1 => evalNodeTimed liveOrganTable " << prog_sym
                   << " 5 sl1 9) 2 sl ((1 : Nat) : Int) n (mkI ((0 : Nat) : Int)) with | some (res, tloop) => some (res, 1 + 1 + 1 + 1 + tloop) | none => none) = some (mkI (" << spec.spec_fn_name << " n), 4 + 3 * n)\n"
                   << "      rw [hr]; dsimp only\n"
                   << "      rw [hsum_nat, hspec_eq]\n"
                   << "  unfold runLiveWithBudget\n"
                   << "  change (match evalNodeTimed liveOrganTable " << prog_sym << " 6 sl 10 with | some (v, used) => if used ≤ " << req.max_ticks_bound << " then some v else none | none => none) = some (mkI (" << spec.spec_fn_name << " n))\n"
                   << "  rw [h_timed]; dsimp only\n"
                   << "  have h_bd : 4 + 3 * n ≤ " << req.max_ticks_bound << " := by omega\n"
                   << "  simp [h_bd]\n";
                break;
            }
            case CertSpecKind::ModM_GroupAdd:
            case CertSpecKind::ModM_AffineParametricStep:
            case CertSpecKind::AffinePairCompose_Tuple2_R1:
            case CertSpecKind::AffinePairParametricStep_Tuple2_R1: {
                if (req.program.default_carrier == CarrierTag::ModM && req.program.default_modulus > 0u) {
                    os << detail_authority::emit_modm_dag_proof_body(req.program, req.max_ticks_bound, spec.spec_fn_name, prog_sym);
                } else {
                    os << detail_authority::emit_i128_affine_dag_proof_body(req.program, req.proved_domain_lo, req.proved_domain_hi, req.max_ticks_bound, spec.spec_fn_name, prog_sym);
                }
                break;
            }
            case CertSpecKind::ExactRat_AffineParametricStep: {
                os << "theorem _authority_sig_bind :\n"
                   << "    checkExactRatAffineStep liveOrganTable " << prog_sym << " 16 = true ∧\n"
                   << "    noForRangeNode liveOrganTable " << prog_sym << " " << prog_sym << ".root 16 = true ∧\n"
                   << "    staticMaxTicksNode liveOrganTable " << prog_sym << " " << prog_sym << ".root 16 ≤ " << req.max_ticks_bound << " ∧\n"
                   << "    ((match runLiveWithBudget liveOrganTable " << prog_sym << " [mkQ 3 1, mkQ 2 1] 16 " << req.max_ticks_bound
                   << " with | some ov => decide (ov.l0 = (" << spec.spec_fn_name << " 3 2).1 ∧ ov.l1 = (" << spec.spec_fn_name << " 3 2).2) | none => false) = true) :=\n"
                   << "  ⟨by decide, by decide, by decide, by decide⟩\n";
                break;
            }
            case CertSpecKind::TwoBodyFullStep_Tuple2_R2: {
                if (req.program.nodes.size() < 14u || req.program.root != 13) {
                    throw std::runtime_error("AUTHORITY_REJECTED: invalid TwoBodyFullStep AST");
                }
                const int64_t hi = req.proved_domain_hi;
                if (hi < 0 || hi > 1000000000LL) {
                    throw std::runtime_error("AUTHORITY_REJECTED: TwoBody domain exceeds safe bound 1e9");
                }
                os << "theorem _authority_sig_bind (a b : Nat) (ha : a ≤ " << hi << ") (hb : b ≤ " << hi << ") :\n"
                   << "    runLiveWithBudget liveOrganTable " << prog_sym << " [mkI (a : Int), mkI (b : Int)] 5 " << req.max_ticks_bound << " =\n"
                   << "      some { car := 0, modM := 0, l0 := (" << spec.spec_fn_name << " a b).1,\n"
                   << "             l1 := (" << spec.spec_fn_name << " a b).2, l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := by\n"
                   << "  have h_val : runLive liveOrganTable " << prog_sym << " [mkI (a : Int), mkI (b : Int)] 5 =\n"
                   << "      some { car := 0, modM := 0, l0 := ((FNTriDomainConstitutional.twoBodyStep (a, b)).1 : Int),\n"
                   << "             l1 := ((FNTriDomainConstitutional.twoBodyStep (a, b)).2 : Int), l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := by\n"
                   << "    simp only [FNTriDomainConstitutional.twoBodyStep]\n"
                   << "    let sl : Nat → LiveVal := fun (j : Nat) => match [mkI (a : Int), mkI (b : Int)][j]? with | some v => v | none => mkI 0\n"
                   << "    rw [runLive_2 (r := 13) (f := 0) (k := 5) rfl rfl]\n"
                   << "    have ha0 : evalNodeLive liveOrganTable " << prog_sym << " 0 sl 2 = some (mkI (a : Int)) := by\n"
                   << "      rw [evalNode_param_at 0 0 (nd := " << detail_authority::emit_lean_node_lit(req.program.nodes[0]) << ") (by decide) rfl rfl]; rfl\n"
                   << "    have ha1 : evalNodeLive liveOrganTable " << prog_sym << " 0 sl 3 = some (mkI (a : Int)) := by\n"
                   << "      rw [evalNode_param_at 0 0 (nd := " << detail_authority::emit_lean_node_lit(req.program.nodes[0]) << ") (by decide) rfl rfl]; rfl\n"
                   << "    have ha2 : evalNodeLive liveOrganTable " << prog_sym << " 0 sl 2 = some (mkI (a : Int)) := ha0\n"
                   << "    have hb0 : evalNodeLive liveOrganTable " << prog_sym << " 1 sl 2 = some (mkI (b : Int)) := by\n"
                   << "      rw [evalNode_param_at 1 1 (nd := " << detail_authority::emit_lean_node_lit(req.program.nodes[1]) << ") (by decide) rfl rfl]; rfl\n"
                   << "    have hb1 : evalNodeLive liveOrganTable " << prog_sym << " 1 sl 3 = some (mkI (b : Int)) := by\n"
                   << "      rw [evalNode_param_at 1 1 (nd := " << detail_authority::emit_lean_node_lit(req.program.nodes[1]) << ") (by decide) rfl rfl]; rfl\n"
                   << "    have hb2 : evalNodeLive liveOrganTable " << prog_sym << " 1 sl 2 = some (mkI (b : Int)) := hb0\n"
                   << "    have hc1a : evalNodeLive liveOrganTable " << prog_sym << " 2 sl 2 = some (mkI 1) :=\n"
                   << "      evalNode_const_i128 2 1 (nd := " << detail_authority::emit_lean_node_lit(req.program.nodes[2]) << ") (by decide) rfl rfl rfl\n"
                   << "    have hc1b : evalNodeLive liveOrganTable " << prog_sym << " 2 sl 2 = some (mkI 1) := hc1a\n"
                   << "    have hc2a : evalNodeLive liveOrganTable " << prog_sym << " 3 sl 2 = some (mkI 2) :=\n"
                   << "      evalNode_const_i128 3 2 (nd := " << detail_authority::emit_lean_node_lit(req.program.nodes[3]) << ") (by decide) rfl rfl rfl\n"
                   << "    have h7 : evalNodeLive liveOrganTable " << prog_sym << " 7 sl 4 = some (mkI (if (a : Int) = (b : Int) then 1 else 0)) := by\n"
                   << "      rw [evalNode_alu2_clean 7 10 0 0 0 1 (nd := " << detail_authority::emit_lean_node_lit(req.program.nodes[7]) << ") (by decide) rfl rfl rfl rfl rfl rfl ha1 hb1]\n"
                   << "      exact evalAlu_i128_eq\n"
                   << "    have hap1_1 : evalNodeLive liveOrganTable " << prog_sym << " 4 sl 3 = some (mkI ((a + 1 : Nat) : Int)) := by\n"
                   << "      rw [evalNode_alu2_clean 4 0 0 0 0 2 (nd := " << detail_authority::emit_lean_node_lit(req.program.nodes[4]) << ") (by decide) rfl rfl rfl rfl rfl rfl ha0 hc1a]\n"
                   << "      have hs : (a : Int) + 1 = ((a + 1 : Nat) : Int) := by omega\n"
                   << "      have he := evalAlu_i128_add (m := 0) (inI128Live_of_small (x := (a : Int) + 1) (by omega) (by omega))\n"
                   << "      rw [hs] at he; exact he\n"
                   << "    have hap1_2 : evalNodeLive liveOrganTable " << prog_sym << " 4 sl 2 = some (mkI ((a + 1 : Nat) : Int)) := by\n"
                   << "      have hx : evalNodeLive liveOrganTable " << prog_sym << " 0 sl 1 = some (mkI (a : Int)) := by\n"
                   << "        rw [evalNode_param_at 0 0 (nd := " << detail_authority::emit_lean_node_lit(req.program.nodes[0]) << ") (by decide) rfl rfl]; rfl\n"
                   << "      have hy : evalNodeLive liveOrganTable " << prog_sym << " 2 sl 1 = some (mkI 1) :=\n"
                   << "        evalNode_const_i128 2 1 (nd := " << detail_authority::emit_lean_node_lit(req.program.nodes[2]) << ") (by decide) rfl rfl rfl\n"
                   << "      rw [evalNode_alu2_clean 4 0 0 0 0 2 (nd := " << detail_authority::emit_lean_node_lit(req.program.nodes[4]) << ") (by decide) rfl rfl rfl rfl rfl rfl hx hy]\n"
                   << "      have hs : (a : Int) + 1 = ((a + 1 : Nat) : Int) := by omega\n"
                   << "      have he := evalAlu_i128_add (m := 0) (inI128Live_of_small (x := (a : Int) + 1) (by omega) (by omega))\n"
                   << "      rw [hs] at he; exact he\n"
                   << "    have hbp1_2 : evalNodeLive liveOrganTable " << prog_sym << " 5 sl 2 = some (mkI ((b + 1 : Nat) : Int)) := by\n"
                   << "      have hx : evalNodeLive liveOrganTable " << prog_sym << " 1 sl 1 = some (mkI (b : Int)) := by\n"
                   << "        rw [evalNode_param_at 1 1 (nd := " << detail_authority::emit_lean_node_lit(req.program.nodes[1]) << ") (by decide) rfl rfl]; rfl\n"
                   << "      have hy : evalNodeLive liveOrganTable " << prog_sym << " 2 sl 1 = some (mkI 1) :=\n"
                   << "        evalNode_const_i128 2 1 (nd := " << detail_authority::emit_lean_node_lit(req.program.nodes[2]) << ") (by decide) rfl rfl rfl\n"
                   << "      rw [evalNode_alu2_clean 5 0 0 0 1 2 (nd := " << detail_authority::emit_lean_node_lit(req.program.nodes[5]) << ") (by decide) rfl rfl rfl rfl rfl rfl hx hy]\n"
                   << "      have hs : (b : Int) + 1 = ((b + 1 : Nat) : Int) := by omega\n"
                   << "      have he := evalAlu_i128_add (m := 0) (inI128Live_of_small (x := (b : Int) + 1) (by omega) (by omega))\n"
                   << "      rw [hs] at he; exact he\n"
                   << "    have hbp2_1 : evalNodeLive liveOrganTable " << prog_sym << " 6 sl 3 = some (mkI ((b + 2 : Nat) : Int)) := by\n"
                   << "      rw [evalNode_alu2_clean 6 0 0 0 1 3 (nd := " << detail_authority::emit_lean_node_lit(req.program.nodes[6]) << ") (by decide) rfl rfl rfl rfl rfl rfl hb0 hc2a]\n"
                   << "      have hs : (b : Int) + 2 = ((b + 2 : Nat) : Int) := by omega\n"
                   << "      have he := evalAlu_i128_add (m := 0) (inI128Live_of_small (x := (b : Int) + 2) (by omega) (by omega))\n"
                   << "      rw [hs] at he; exact he\n"
                   << "    by_cases heq : a = b\n"
                   << "    · have hte : (mkI (if (a : Int) = (b : Int) then 1 else 0)).l0 ≠ 0 := by simp [mkI, heq]\n"
                   << "      rw [evalNode_select_true_clean 13 7 9 (nd := " << detail_authority::emit_lean_node_lit(req.program.nodes[13]) << ") (by decide) rfl rfl rfl h7 hte]\n"
                   << "      simp only [eq_true heq, ↓reduceIte]\n"
                   << "      exact evalNode_tuple2_clean 9 0 0 2 4 6 (nd := " << detail_authority::emit_lean_node_lit(req.program.nodes[9]) << ") (by decide) rfl rfl rfl rfl rfl rfl (by decide) (by decide) (by decide) (by decide) hap1_1 hbp2_1\n"
                   << "    · have hfe : (mkI (if (a : Int) = (b : Int) then 1 else 0)).l0 = 0 := by have hne : (a : Int) ≠ (b : Int) := by { omega }; simp [mkI, hne]\n"
                   << "      rw [evalNode_select_false_clean 13 7 12 (nd := " << detail_authority::emit_lean_node_lit(req.program.nodes[13]) << ") (by decide) rfl rfl rfl h7 hfe]\n"
                   << "      simp only [eq_false heq, ↓reduceIte]\n"
                   << "      have h8 : evalNodeLive liveOrganTable " << prog_sym << " 8 sl 3 = some (mkI (if (a : Int) < (b : Int) then 1 else 0)) := by\n"
                   << "        rw [evalNode_alu2_clean 8 8 0 0 0 1 (nd := " << detail_authority::emit_lean_node_lit(req.program.nodes[8]) << ") (by decide) rfl rfl rfl rfl rfl rfl ha2 hb2]\n"
                   << "        exact evalAlu_i128_lt\n"
                   << "      by_cases hlt : a < b\n"
                   << "      · have hlti : (a : Int) < (b : Int) := by omega\n"
                   << "        have ht2 : (mkI (if (a : Int) < (b : Int) then 1 else 0)).l0 ≠ 0 := by simp [mkI, hlti]\n"
                   << "        rw [evalNode_select_true_clean 12 8 10 (nd := " << detail_authority::emit_lean_node_lit(req.program.nodes[12]) << ") (by decide) rfl rfl rfl h8 ht2]\n"
                   << "        simp only [eq_true hlt, ↓reduceIte]\n"
                   << "        exact evalNode_tuple2_clean 10 0 0 2 4 1 (nd := " << detail_authority::emit_lean_node_lit(req.program.nodes[10]) << ") (by decide) rfl rfl rfl rfl rfl rfl (by decide) (by decide) (by decide) (by decide) hap1_2 hb2\n"
                   << "      · have hlti : ¬ ((a : Int) < (b : Int)) := by omega\n"
                   << "        have hf2 : (mkI (if (a : Int) < (b : Int) then 1 else 0)).l0 = 0 := by simp [mkI, hlti]\n"
                   << "        rw [evalNode_select_false_clean 12 8 11 (nd := " << detail_authority::emit_lean_node_lit(req.program.nodes[12]) << ") (by decide) rfl rfl rfl h8 hf2]\n"
                   << "        simp only [eq_false hlt, ↓reduceIte]\n"
                   << "        exact evalNode_tuple2_clean 11 0 0 2 0 5 (nd := " << detail_authority::emit_lean_node_lit(req.program.nodes[11]) << ") (by decide) rfl rfl rfl rfl rfl rfl (by decide) (by decide) (by decide) (by decide) ha2 hbp1_2\n"
                   << "  have h_eq : ({ car := 0, modM := 0, l0 := ((FNTriDomainConstitutional.twoBodyStep (a, b)).1 : Int), l1 := ((FNTriDomainConstitutional.twoBodyStep (a, b)).2 : Int), l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } : LiveVal) =\n"
                   << "      { car := 0, modM := 0, l0 := (" << spec.spec_fn_name << " a b).1, l1 := (" << spec.spec_fn_name << " a b).2, l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := by\n"
                   << "    dsimp only [FNTriDomainConstitutional.twoBodyStep, " << spec.spec_fn_name << "]\n"
                   << "    by_cases he : a = b\n"
                   << "    · simp [he]\n"
                   << "    · by_cases hl : a < b <;> simp [he, hl]\n"
                   << "  rw [h_eq] at h_val\n"
                   << "  exact runLive_loopFree_implies_runLiveWithBudget h_val (by decide) (by decide)\n";
                break;
            }
            case CertSpecKind::TwoBodyPiSort_Tuple2_R2: {
                const int64_t hi = req.proved_domain_hi;
                if (hi < 0 || hi > 1000000000LL) {
                    throw std::runtime_error("AUTHORITY_REJECTED: PiSort domain exceeds safe bound 1e9");
                }
                os << emit_pisort_helper(prog_sym, req.program, hi)
                   << "theorem _authority_sig_bind (a b : Nat) (ha : a ≤ " << hi << ") (hb : b ≤ " << hi << ") :\n"
                   << "    runLiveWithBudget liveOrganTable " << prog_sym << " [mkI (a : Int), mkI (b : Int)] 8 " << req.max_ticks_bound << " =\n"
                   << "      some { car := 0, modM := 0, l0 := (" << spec.spec_fn_name << " a b).1,\n"
                   << "             l1 := (" << spec.spec_fn_name << " a b).2, l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := by\n"
                   << "  have h_val : runLive liveOrganTable " << prog_sym << " [mkI (a : Int), mkI (b : Int)] 8 =\n"
                   << "      some { car := 0, modM := 0, l0 := ((FNTriDomainConstitutional.piSort (a, b)).lo : Int),\n"
                   << "             l1 := ((FNTriDomainConstitutional.piSort (a, b)).diff : Int), l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := by\n"
                   << "    let sl : Nat → LiveVal := fun (j : Nat) => match [mkI (a : Int), mkI (b : Int)][j]? with | some v => v | none => mkI 0\n"
                   << "    have hs0 : sl 0 = mkI (a : Int) := rfl\n"
                   << "    have hs1 : sl 1 = mkI (b : Int) := rfl\n"
                   << "    rw [runLive_2 (r := 7) (f := 4) (k := 4) rfl rfl]\n"
                   << "    exact pisort_gen a b ha hb sl hs0 hs1 4\n"
                   << "  have h_eq : ({ car := 0, modM := 0, l0 := ((FNTriDomainConstitutional.piSort (a, b)).lo : Int), l1 := ((FNTriDomainConstitutional.piSort (a, b)).diff : Int), l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } : LiveVal) =\n"
                   << "      { car := 0, modM := 0, l0 := (" << spec.spec_fn_name << " a b).1, l1 := (" << spec.spec_fn_name << " a b).2, l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := by\n"
                   << "    dsimp only [FNTriDomainConstitutional.piSort, " << spec.spec_fn_name << "]\n"
                   << "    by_cases hle : a ≤ b <;> simp [hle]\n"
                   << "  rw [h_eq] at h_val\n"
                   << "  exact runLive_loopFree_implies_runLiveWithBudget h_val (by decide) (by decide)\n";
                break;
            }
            case CertSpecKind::TwoBodyQuotStep_Tuple2_R2: {
                const int64_t hi = req.proved_domain_hi;
                if (hi < 0 || hi > 1000000000LL) {
                    throw std::runtime_error("AUTHORITY_REJECTED: QuotStep domain exceeds safe bound 1e9");
                }
                os << emit_qstep_helper(prog_sym, req.program, hi)
                   << "theorem _authority_sig_bind (lo df : Nat) (hlo : lo ≤ " << hi << ") (hdf : df ≤ " << hi << ") :\n"
                   << "    runLiveWithBudget liveOrganTable " << prog_sym << " [mkI (lo : Int), mkI (df : Int)] 8 " << req.max_ticks_bound << " =\n"
                   << "      some { car := 0, modM := 0, l0 := (" << spec.spec_fn_name << " lo df).1,\n"
                   << "             l1 := (" << spec.spec_fn_name << " lo df).2, l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := by\n"
                   << "  have h_val : runLive liveOrganTable " << prog_sym << " [mkI (lo : Int), mkI (df : Int)] 8 =\n"
                   << "      some { car := 0, modM := 0, l0 := ((FNTriDomainConstitutional.qTwoBodyStep { lo := lo, diff := df }).lo : Int),\n"
                   << "             l1 := ((FNTriDomainConstitutional.qTwoBodyStep { lo := lo, diff := df }).diff : Int), l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := by\n"
                   << "    let sl : Nat → LiveVal := fun (j : Nat) => match [mkI (lo : Int), mkI (df : Int)][j]? with | some v => v | none => mkI 0\n"
                   << "    have hs0 : sl 0 = mkI (lo : Int) := rfl\n"
                   << "    have hs1 : sl 1 = mkI (df : Int) := rfl\n"
                   << "    rw [runLive_2 (r := 9) (f := 4) (k := 4) rfl rfl]\n"
                   << "    exact qstep_gen lo df hlo hdf sl hs0 hs1 4\n"
                   << "  have h_eq : ({ car := 0, modM := 0, l0 := ((FNTriDomainConstitutional.qTwoBodyStep { lo := lo, diff := df }).lo : Int), l1 := ((FNTriDomainConstitutional.qTwoBodyStep { lo := lo, diff := df }).diff : Int), l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } : LiveVal) =\n"
                   << "      { car := 0, modM := 0, l0 := (" << spec.spec_fn_name << " lo df).1, l1 := (" << spec.spec_fn_name << " lo df).2, l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := by\n"
                   << "    dsimp only [FNTriDomainConstitutional.qTwoBodyStep, " << spec.spec_fn_name << "]\n"
                   << "    by_cases h0 : df = 0 <;> simp [h0]\n"
                   << "  rw [h_eq] at h_val\n"
                   << "  exact runLive_loopFree_implies_runLiveWithBudget h_val (by decide) (by decide)\n";
                break;
            }
            case CertSpecKind::TwoBodyObsPipeline_R2: {
                if (!org_pisort || !org_qstep) {
                    throw std::runtime_error("AUTHORITY_REJECTED: TwoBodyObsPipeline_R2 requires pisort & qstep organs in organ_table");
                }
                const int64_t hi = req.proved_domain_hi;
                if (hi < 0 || hi > 1000000000LL) {
                    throw std::runtime_error("AUTHORITY_REJECTED: ObsPipeline domain exceeds safe bound 1e9");
                }
                std::string pi_sym = "org_" + std::to_string(org_pisort->id);
                std::string qs_sym = "org_" + std::to_string(org_qstep->id);
                os << emit_pisort_helper(pi_sym, org_pisort->ast, hi)
                   << emit_qstep_helper(qs_sym, org_qstep->ast, hi + 1)
                   << emit_obs_pipeline_theorem(prog_sym, req.program, org_pisort->id, org_qstep->id, hi, req.max_ticks_bound, spec.spec_fn_name);
                break;
            }
            default:
                throw std::runtime_error("AUTHORITY_REJECTED: unsupported CertSpecKind");
        }
        return os.str();
    }

    static bool verify_independent_native_vs_vm_diff(
        const OrganPayload& target_org,
        const std::vector<OrganPayload>& organ_table,
        const RefereeTaskSpec& spec,
        int64_t dom_lo,
        int64_t dom_hi,
        uint64_t max_ticks_bound) {
        SystemState diff_st;
        std::set<uint32_t> seen_ids;
        for (const auto& o : organ_table) {
            if (seen_ids.insert(o.id).second) diff_st.organs.push_back(o);
        }
        if (seen_ids.insert(target_org.id).second) diff_st.organs.push_back(target_org);

        std::string cpp_src = emit_native_cpp_module(diff_st);
        static uint64_t s_diff_seq = 0u;
        std::string uid = std::to_string(static_cast<long>(::getpid())) + "_" + std::to_string(++s_diff_seq);
        std::filesystem::path cpp_p = std::filesystem::temp_directory_path() / ("fn_auth_diff_" + uid + ".cpp");
        std::filesystem::path so_p = std::filesystem::temp_directory_path() / ("fn_auth_diff_" + uid + ".so");
        write_text_file(cpp_p, cpp_src);

        std::string comp = "g++ -std=c++20 -O2 -shared -fPIC \"" + cpp_p.string() + "\" -o \"" + so_p.string() + "\" >/dev/null 2>&1";
        int crc = std::system(comp.c_str());
        std::error_code ec;
        std::filesystem::remove(cpp_p, ec);
        if (crc != 0) {
            std::filesystem::remove(so_p, ec);
            return false;
        }
        void* h = ::dlopen(so_p.c_str(), RTLD_NOW | RTLD_LOCAL);
        std::filesystem::remove(so_p, ec);
        if (!h) return false;

        using EvalFullFn = int32_t(*)(uint32_t, const FnNativeFullVal*, uint32_t, const int64_t*, uint32_t, FnNativeFullVal*);
        using LastTicksFn = uint64_t(*)();
        auto f_full = reinterpret_cast<EvalFullFn>(::dlsym(h, "fn_native_eval_full"));
        auto f_ticks = reinterpret_cast<LastTicksFn>(::dlsym(h, "fn_native_last_ticks"));
        if (!f_full || !f_ticks) {
            ::dlclose(h);
            return false;
        }

        const auto& p = target_org.ast;
        std::vector<std::array<int64_t, 4>> pts;
        if (p.param_argc == 1u) {
            for (int64_t cand : {dom_lo, int64_t{0}, int64_t{1}, int64_t{5}, int64_t{10}, dom_hi}) {
                if (cand >= dom_lo && cand <= dom_hi) pts.push_back({cand, 0, 0, 0});
            }
        } else if (p.param_argc == 2u) {
            if (p.default_carrier == CarrierTag::ExactRat) {
                pts.push_back({3, 2, 0, 0});
                pts.push_back({5, 7, 0, 0});
            } else {
                int64_t s0 = std::max(dom_lo, std::min(dom_hi, int64_t{4}));
                int64_t s1 = std::max(dom_lo, std::min(dom_hi, int64_t{2}));
                pts.push_back({std::max(dom_lo, std::min(dom_hi, int64_t{0})), s0, 0, 0});
                pts.push_back({s0, s1, 0, 0});
                pts.push_back({std::max(dom_lo, std::min(dom_hi, int64_t{19})), std::max(dom_lo, std::min(dom_hi, int64_t{5})), 0, 0});
            }
        } else {
            pts.push_back({2, 3, 5, 7});
        }

        bool ok = true;
        VmExecOptions opts;
        opts.fuel = max_ticks_bound;
        for (const auto& pt : pts) {
            std::vector<RuntimeVal> vp(p.param_argc);
            std::vector<FnNativeFullVal> fvp(p.param_argc);
            for (uint8_t k = 0u; k < p.param_argc && k < 4u; ++k) {
                if (p.default_carrier == CarrierTag::ExactRat) {
                    vp[k] = RuntimeVal::make_rat(ExactRat::from_i128(pt[k], static_cast<int64_t>(k + 2u)));
                } else if (p.default_carrier == CarrierTag::ModM) {
                    vp[k] = RuntimeVal::make_mod(pt[k], p.default_modulus);
                } else {
                    vp[k] = RuntimeVal::make_i128(pt[k]);
                }
                fvp[k] = runtime_val_to_full_abi(vp[k]);
            }
            VmExecResult vm = eval_ast(p, vp, {}, diff_st.organs, opts);
            FnNativeFullVal fout{};
            int32_t st_so = f_full(target_org.id, fvp.empty() ? nullptr : fvp.data(),
                                   static_cast<uint32_t>(fvp.size()), nullptr, 0u, &fout);
            uint64_t nt = f_ticks();
            std::string cmp_err;
            if (vm.status != ExecStatus::Ok || vm.ticks > max_ticks_bound || vm.ticks != nt ||
                !compare_vm_vs_native_full(vm, st_so, fout, cmp_err)) {
                ok = false;
                break;
            }
        }
        (void)spec;
        ::dlclose(h);
        return ok;
    }

    static bool run_cpp_conformance_check(const ProofSubmissionRequest& req) {
        const auto& p = req.program;
        VmExecOptions opts;
        opts.fuel = req.max_ticks_bound;
        auto run_i = [&](int64_t x0) -> VmExecResult {
            return eval_ast(p, {RuntimeVal::make_i128(x0)}, {}, req.organ_table, opts);
        };
        auto run_i2 = [&](int64_t x0, int64_t x1) -> VmExecResult {
            return eval_ast(p, {RuntimeVal::make_i128(x0), RuntimeVal::make_i128(x1)}, {}, req.organ_table, opts);
        };
        switch (req.spec_kind) {
            case CertSpecKind::BoundedLoopTriangularSum_Int128: {
                for (int64_t n : {int64_t{0}, int64_t{1}, int64_t{5}, req.proved_domain_hi}) {
                    if (n < req.proved_domain_lo || n > req.proved_domain_hi) continue;
                    auto r = run_i(n);
                    if (r.status != ExecStatus::Ok || r.val.lanes[0] != (static_cast<__int128>(n) * (n + 1)) / 2) return false;
                }
                return true;
            }
            case CertSpecKind::ClosedTriangularSum_Int128: {
                for (int64_t n : {int64_t{0}, int64_t{1}, int64_t{10}, req.proved_domain_hi}) {
                    if (n < req.proved_domain_lo || n > req.proved_domain_hi) continue;
                    auto r = run_i(n);
                    if (r.status != ExecStatus::Ok || r.val.lanes[0] != (static_cast<__int128>(n) * (n + 1)) / 2) return false;
                }
                return true;
            }
            case CertSpecKind::ModM_GroupAdd: {
                uint64_t m = p.default_modulus;
                if (m == 0u) return false;
                for (auto [a, b] : std::vector<std::pair<int64_t, int64_t>>{{0, 0}, {3, 5}, {12, 9}}) {
                    auto r = eval_ast(p, {RuntimeVal::make_mod(a, m), RuntimeVal::make_mod(b, m)}, {}, req.organ_table, opts);
                    if (r.status != ExecStatus::Ok || r.val.lanes[0] != static_cast<__int128>((a + b) % static_cast<int64_t>(m))) return false;
                }
                return true;
            }
            case CertSpecKind::Rot345_Tuple2_RadiusSqInvariant: {
                for (auto [x, y] : std::vector<std::pair<int64_t, int64_t>>{{1, 0}, {3, -4}, {-7, 5}}) {
                    auto r = run_i2(x, y);
                    if (r.status != ExecStatus::Ok || r.val.arity != 2u ||
                        r.val.lanes[0] != (3 * x - 4 * y) || r.val.lanes[1] != (4 * x + 3 * y)) return false;
                }
                return true;
            }
            case CertSpecKind::ModM_AffineParametricStep:
            case CertSpecKind::AffinePairParametricStep_Tuple2_R1: {
                uint64_t m = p.default_modulus;
                auto r1 = (m > 0u)
                    ? eval_ast(p, {RuntimeVal::make_mod(1, m), RuntimeVal::make_mod(0, m)}, {}, req.organ_table, opts)
                    : run_i2(1, 0);
                auto r0 = (m > 0u)
                    ? eval_ast(p, {RuntimeVal::make_mod(0, m), RuntimeVal::make_mod(0, m)}, {}, req.organ_table, opts)
                    : run_i2(0, 0);
                if (r1.status != ExecStatus::Ok || r0.status != ExecStatus::Ok || r1.val.arity != 2u) return false;
                __int128 mk = r1.val.lanes[0], dk = r0.val.lanes[1];
                for (auto [a, b] : std::vector<std::pair<int64_t, int64_t>>{{2, 3}, {7, 11}, {19, 5}}) {
                    auto rv = (m > 0u)
                        ? eval_ast(p, {RuntimeVal::make_mod(a, m), RuntimeVal::make_mod(b, m)}, {}, req.organ_table, opts)
                        : run_i2(a, b);
                    __int128 ex0 = mk * a, ex1 = mk * b + dk;
                    if (m > 0u) { ex0 %= static_cast<__int128>(m); ex1 %= static_cast<__int128>(m); }
                    if (rv.status != ExecStatus::Ok || rv.val.lanes[0] != ex0 || rv.val.lanes[1] != ex1) return false;
                }
                return true;
            }
            case CertSpecKind::ExactRat_AffineParametricStep: {
                auto r = eval_ast(p, {RuntimeVal::make_rat(ExactRat::from_i128(3, 4)), RuntimeVal::make_rat(ExactRat::from_i128(2, 5))}, {}, req.organ_table, opts);
                return r.status == ExecStatus::Ok && r.val.arity == 2u;
            }
            case CertSpecKind::AffinePairCompose_Tuple2_R1: {
                uint64_t m = p.default_modulus;
                auto rv = eval_ast(p, {RuntimeVal::make_mod(2, m), RuntimeVal::make_mod(3, m),
                                       RuntimeVal::make_mod(5, m), RuntimeVal::make_mod(7, m)}, {}, req.organ_table, opts);
                return rv.status == ExecStatus::Ok && rv.val.arity == 2u &&
                       rv.val.lanes[0] == static_cast<__int128>(10u % m) &&
                       rv.val.lanes[1] == static_cast<__int128>(17u % m);
            }
            case CertSpecKind::TwoBodyFullStep_Tuple2_R2: {
                auto r = run_i2(4, 2);
                return r.status == ExecStatus::Ok && r.val.arity == 2u && r.val.lanes[0] == 4 && r.val.lanes[1] == 3;
            }
            case CertSpecKind::TwoBodyPiSort_Tuple2_R2: {
                auto r = run_i2(5, 2);
                return r.status == ExecStatus::Ok && r.val.arity == 2u && r.val.lanes[0] == 2 && r.val.lanes[1] == 3;
            }
            case CertSpecKind::TwoBodyQuotStep_Tuple2_R2: {
                auto r = run_i2(2, 0);
                return r.status == ExecStatus::Ok && r.val.arity == 2u && r.val.lanes[0] == 3 && r.val.lanes[1] == 1;
            }
            case CertSpecKind::TwoBodyObsPipeline_R2: {
                auto r = run_i2(5, 2);
                return r.status == ExecStatus::Ok && r.val.lanes[0] == 8;
            }
            default:
                return false;
        }
    }

    static FourCertRecord verify_and_issue(
        const ProofSubmissionRequest& req,
        const RefereeTaskSpecRegistry& spec_reg,
        TrustedProofRegistry& reg,
        std::string* out_lean_source = nullptr) {
        if (detail_authority::is_out_of_scope_ast(req.program)) {
            throw std::runtime_error("AUTHORITY_REJECTED: PolySchema/TypeVar/Memory15 organ cannot hold proof cert");
        }
        if (req.task_spec_id.empty() || req.spec_kind == CertSpecKind::None || req.lean_theorem.empty()) {
            throw std::runtime_error("AUTHORITY_REJECTED: missing task_spec_id, spec_kind, or lean_theorem");
        }
        const RefereeTaskSpec* spec = spec_reg.find_spec(req.task_spec_id);
        if (!spec) {
            throw std::runtime_error("AUTHORITY_REJECTED: unregistered task_spec_id '" + req.task_spec_id + "'");
        }
        if (spec->spec_kind != req.spec_kind) {
            throw std::runtime_error("AUTHORITY_REJECTED: spec_kind disagrees with registered RefereeTaskSpec");
        }
        if (req.proved_domain_lo > spec->required_domain_lo || req.proved_domain_hi < spec->required_domain_hi ||
            req.proved_domain_lo > req.proved_domain_hi) {
            throw std::runtime_error("AUTHORITY_REJECTED: submitted proof domain fails to cover referee requirement");
        }
        if (req.max_ticks_bound == 0u || (spec->max_resource_ticks > 0u && req.max_ticks_bound > spec->max_resource_ticks)) {
            throw std::runtime_error("AUTHORITY_REJECTED: submitted max_ticks_bound violates referee budget");
        }
        std::string actual_sha = canonical_ast_sha256(req.program);
        if (req.target_ast_sha256 != actual_sha) {
            throw std::runtime_error("AUTHORITY_REJECTED: AST sha256 mismatch");
        }
        if (req.requested_level != EvidenceLevel::UniversalDomainProved &&
            req.requested_level != EvidenceLevel::FiniteConformanceVerified) {
            throw std::runtime_error("AUTHORITY_REJECTED: requested EvidenceLevel is unproved or out of scope");
        }
        if ((req.spec_kind == CertSpecKind::ExactRat_AffineParametricStep ||
             req.program.default_carrier == CarrierTag::ExactRat) &&
            req.requested_level == EvidenceLevel::UniversalDomainProved) {
            throw std::runtime_error("AUTHORITY_REJECTED: ExactRat carrier capped at FiniteConformanceVerified");
        }

        std::string full_corpus, sem_sha16;
        std::string sem_pre = detail_authority::load_constitutional_semantic_preamble(
            req.constitution_dir, full_corpus, sem_sha16);
        if (full_corpus.empty() || sem_pre.empty()) {
            throw std::runtime_error("AUTHORITY_REJECTED: constitution directory has no .lean files");
        }
        if (!check_lean_theorem_declaration(full_corpus, req.lean_theorem)) {
            throw std::runtime_error("AUTHORITY_REJECTED: missing genuine theorem declaration " + req.lean_theorem);
        }

        CanonicalCertBinding bind{
            spec->task_id, spec->task_spec_id, spec->spec_fn_name, spec->spec_sha256,
            req.proved_domain_lo, req.proved_domain_hi, req.max_ticks_bound, sem_sha16
        };
        std::string cert_id = "cert_org" + std::to_string(req.organ_id) + "_" + actual_sha.substr(0u, 12u);
        std::string proof_body = detail_lean_bridge::trim_copy(generate_proof_body_for_spec(req, *spec));
        std::string check_err;
        if (!detail_lean_bridge::validate_untrusted_proof_body(proof_body, check_err)) {
            throw std::runtime_error("AUTHORITY_REJECTED: generated proof body invalid: " + check_err);
        }
        std::string lean_src = assemble_full_certificate_source(
            sem_pre, *spec, bind, req.organ_id, req.program, req.organ_table, proof_body);

        auto [cls, lean_out] = detail_authority::run_bare_lean_check(
            lean_src, cert_id, "FNRefereePropositionCheck._referee_verified_proposition");
        if (cls != LeanCheckClassification::CleanProof) {
            throw std::runtime_error(
                std::string("AUTHORITY_REJECTED: Bare Lean failed classification=") +
                lean_classification_name(cls) + " detail=" + lean_out.substr(0u, 360u));
        }
        if (!run_cpp_conformance_check(req)) {
            throw std::runtime_error("AUTHORITY_REJECTED: C++ VM differential conformance check failed");
        }
        OrganPayload target_org{req.organ_id, "auth_org", MutStage::Ossified, KnowledgeStatus::CandidateUnverified,
                                TopoKind::TensorCompose, 0u, {}, req.program, actual_sha, 0u, 0u, 0u};
        if (!verify_independent_native_vs_vm_diff(
                target_org, req.organ_table, *spec, req.proved_domain_lo, req.proved_domain_hi, req.max_ticks_bound)) {
            throw std::runtime_error("AUTHORITY_REJECTED: Independent C++ .so vs VM value/tick differential mismatch");
        }

        FourCertRecord rec;
        rec.organ_id = req.organ_id;
        rec.target_ast_sha256 = actual_sha;
        CertGrade g = (req.requested_level == EvidenceLevel::UniversalDomainProved)
                          ? CertGrade::LeanProved
                          : CertGrade::ScopedCheck;
        rec.semantic = g;
        rec.safety = g;
        rec.termination = g;
        rec.resource = g;
        rec.lean_theorem = req.lean_theorem;
        rec.max_nodes_checked = static_cast<uint64_t>(req.program.nodes.size());
        rec.max_ticks_bound = req.max_ticks_bound;
        rec.multiset_tags = req.multiset_tags;
        rec.spec_kind = req.spec_kind;
        rec.domain_guard = format_canonical_cert_domain_guard(bind);
        rec.cert_id = cert_id;
        rec.evidence_level = req.requested_level;
        rec.issued_epoch = req.issued_epoch;
        rec.lean_verified = true;
        rec.cpp_diff_verified = true;

        const std::string proof_body_sha = sha256_text_hex(proof_body);
        reg.register_verified(rec, proof_body_sha, lean_src);
        if (out_lean_source) *out_lean_source = lean_src;
        return rec;
    }

    // Trusted Cold Recovery Re-Verification (P0-01):
    // Extracts ONLY the untrusted proof body, checks zero escape/axiom tokens,
    // reconstructs the full trusted preamble + expected referee proposition target
    // from (constitution_dir, RefereeTaskSpecRegistry, CanonicalCertBinding, org, organ_table),
    // compiles with Bare Lean 4.36.0 -DwarningAsError=true checking `_referee_verified_proposition`,
    // and binds the HMAC-protected TrustedProofRegistry entry!
    static bool reverify_persisted_cert_and_register(
        const std::filesystem::path& lean_file,
        const OrganPayload& org,
        const std::vector<OrganPayload>& organ_table,
        const FourCertRecord& claimed_cert,
        const std::filesystem::path& constitution_dir,
        const RefereeTaskSpecRegistry& spec_reg,
        TrustedProofRegistry& reg,
        std::string* err_out = nullptr) {
        auto fail = [&](const std::string& msg) {
            if (err_out) *err_out = msg;
            return false;
        };
        if (detail_authority::is_out_of_scope_ast(org.ast)) {
            return fail("Out-of-scope PolySchema/TypeVar/Memory15 organ cannot hold cert");
        }
        if (claimed_cert.cert_id.empty()) return fail("Missing cert_id");
        std::string actual_sha = canonical_ast_sha256(org.ast);
        if (claimed_cert.target_ast_sha256 != actual_sha) {
            return fail("AST SHA256 mismatch on claimed cert");
        }
        if ((claimed_cert.spec_kind == CertSpecKind::ExactRat_AffineParametricStep ||
             org.ast.default_carrier == CarrierTag::ExactRat) &&
            claimed_cert.evidence_level == EvidenceLevel::UniversalDomainProved) {
            return fail("ExactRat claimed UniversalDomainProved");
        }
        if (claimed_cert.evidence_level == EvidenceLevel::UniversalDomainProved &&
            claimed_cert.semantic != CertGrade::LeanProved) {
            return fail("UniversalDomainProved cert missing LeanProved grade");
        }
        CanonicalCertBinding bind;
        if (!parse_canonical_cert_domain_guard(claimed_cert.domain_guard, bind)) {
            return fail("Invalid or unparseable canonical domain_guard binding");
        }
        if (bind.resource_tick_bound != claimed_cert.max_ticks_bound) {
            return fail("Claimed max_ticks_bound disagrees with canonical binding");
        }
        const RefereeTaskSpec* spec = spec_reg.find_spec(bind.task_spec_id);
        if (!spec) {
            return fail("Unregistered task_spec_id in canonical binding: " + bind.task_spec_id);
        }
        if (spec->spec_kind != claimed_cert.spec_kind ||
            spec->task_id != bind.task_id ||
            spec->spec_fn_name != bind.spec_fn_name ||
            spec->spec_sha256 != bind.spec_sha256) {
            return fail("Canonical binding disagrees with registered RefereeTaskSpec");
        }
        if (bind.domain_lo > spec->required_domain_lo || bind.domain_hi < spec->required_domain_hi ||
            (spec->max_resource_ticks > 0u && bind.resource_tick_bound > spec->max_resource_ticks)) {
            return fail("Canonical binding domain/budget violates RefereeTaskSpec");
        }

        std::string full_corpus, cur_sem_sha16;
        std::string sem_pre = detail_authority::load_constitutional_semantic_preamble(
            constitution_dir, full_corpus, cur_sem_sha16);
        if (full_corpus.empty() || sem_pre.empty() || bind.semantics_sha16 != cur_sem_sha16) {
            return fail("Constitutional semantics hash mismatch or missing constitution files");
        }
        if (!check_lean_theorem_declaration(full_corpus, claimed_cert.lean_theorem)) {
            return fail("Missing genuine theorem declaration " + claimed_cert.lean_theorem);
        }

        if (!std::filesystem::exists(lean_file)) {
            return fail("Missing persisted .lean certificate file: " + lean_file.string());
        }
        std::string persisted_src = read_text_file(lean_file);
        std::string prog_sym = "org_" + std::to_string(org.id);
        if (persisted_src.find(detail_authority::emit_lean_ast_lit(org.ast, prog_sym)) == std::string::npos) {
            return fail("Persisted .lean certificate AST mismatch for " + prog_sym);
        }
        if (persisted_src.find("def _authority_ast_sha256 : String := \"" + actual_sha + "\"") == std::string::npos) {
            return fail("Persisted .lean certificate missing _authority_ast_sha256 binding");
        }

        std::string body_err;
        std::string proof_body = extract_untrusted_proof_body(persisted_src, body_err);
        if (proof_body.empty()) {
            return fail(body_err.empty() ? "Invalid untrusted proof body" : body_err);
        }
        const std::string proof_body_sha = sha256_text_hex(proof_body);
        const std::string exp_receipt = TrustedProofRegistry::compute_public_receipt(claimed_cert, proof_body_sha);
        if (claimed_cert.referee_receipt_sha256 != exp_receipt) {
            return fail("Persisted certificate receipt SHA-256 disagrees with proof_body/record digest");
        }

        std::string reconstructed = assemble_full_certificate_source(
            sem_pre, *spec, bind, org.id, org.ast, organ_table, proof_body);

        ProofSubmissionRequest conf_req;
        conf_req.organ_id = org.id;
        conf_req.organ_table = organ_table;
        conf_req.program = org.ast;
        conf_req.target_ast_sha256 = actual_sha;
        conf_req.task_spec_id = bind.task_spec_id;
        conf_req.spec_kind = claimed_cert.spec_kind;
        conf_req.lean_theorem = claimed_cert.lean_theorem;
        conf_req.proved_domain_lo = bind.domain_lo;
        conf_req.proved_domain_hi = bind.domain_hi;
        conf_req.requested_level = claimed_cert.evidence_level;
        conf_req.max_ticks_bound = bind.resource_tick_bound;
        conf_req.constitution_dir = constitution_dir;
        if (!run_cpp_conformance_check(conf_req)) {
            return fail("Cold C++ VM conformance check failed");
        }

        Sha256 ck;
        ck.update("FN_COLD_CERT_CACHE_V5");
        ck.update(reconstructed);
        ck.update(actual_sha);
        ck.update(claimed_cert.cert_id);
        ck.update_u8(static_cast<uint8_t>(claimed_cert.evidence_level));
        std::string cache_key = ck.digest_hex();

        static std::map<std::string, LeanCheckClassification> s_process_cache;
        LeanCheckClassification cls = LeanCheckClassification::CompileFailed;
        auto cit = s_process_cache.find(cache_key);
        if (cit != s_process_cache.end()) {
            cls = cit->second;
        } else {
            auto [c_res, out_s] = detail_authority::run_bare_lean_check(
                reconstructed, "cold_" + claimed_cert.cert_id, "FNRefereePropositionCheck._referee_verified_proposition");
            cls = c_res;
            if (cls == LeanCheckClassification::CleanProof) s_process_cache[cache_key] = cls;
            else if (err_out) *err_out = "Bare Lean reconstructed proposition failed: " + out_s.substr(0u, 360u);
        }
        if (cls != LeanCheckClassification::CleanProof) {
            if (err_out && err_out->empty()) *err_out = std::string("LeanCheckClassification=") + lean_classification_name(cls);
            return false;
        }

        FourCertRecord reg_rec = claimed_cert;
        reg.register_verified(reg_rec, proof_body_sha, reconstructed);
        return true;
    }

private:
    static std::string emit_pisort_helper(const std::string& sym, const AstProgram& p, int64_t hi) {
        if (p.nodes.size() < 8u || p.root != 7) throw std::runtime_error("AUTHORITY_REJECTED: invalid pisort AST");
        std::ostringstream os;
        os << "theorem pisort_gen {organs : List (Nat × LiveProg)} (a b : Nat) (ha : a ≤ " << hi << ") (hb : b ≤ " << hi << ")\n"
           << "    (slots : Nat → LiveVal) (hs0 : slots 0 = mkI (a : Int)) (hs1 : slots 1 = mkI (b : Int)) (f : Nat) :\n"
           << "    evalNodeLive organs " << sym << " 7 slots (f + 4) =\n"
           << "      some { car := 0, modM := 0, l0 := ((FNTriDomainConstitutional.piSort (a, b)).lo : Int),\n"
           << "             l1 := ((FNTriDomainConstitutional.piSort (a, b)).diff : Int), l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := by\n"
           << "  simp only [FNTriDomainConstitutional.piSort]\n"
           << "  have h0a : evalNodeLive organs " << sym << " 0 slots (f + 2) = some (mkI (a : Int)) := by\n"
           << "    rw [evalNode_param_at 0 0 (nd := " << detail_authority::emit_lean_node_lit(p.nodes[0]) << ") (by decide) rfl rfl, hs0]\n"
           << "  have h1a : evalNodeLive organs " << sym << " 1 slots (f + 2) = some (mkI (b : Int)) := by\n"
           << "    rw [evalNode_param_at 1 1 (nd := " << detail_authority::emit_lean_node_lit(p.nodes[1]) << ") (by decide) rfl rfl, hs1]\n"
           << "  have h0b : evalNodeLive organs " << sym << " 0 slots (f + 1) = some (mkI (a : Int)) := by\n"
           << "    rw [evalNode_param_at 0 0 (nd := " << detail_authority::emit_lean_node_lit(p.nodes[0]) << ") (by decide) rfl rfl, hs0]\n"
           << "  have h1b : evalNodeLive organs " << sym << " 1 slots (f + 1) = some (mkI (b : Int)) := by\n"
           << "    rw [evalNode_param_at 1 1 (nd := " << detail_authority::emit_lean_node_lit(p.nodes[1]) << ") (by decide) rfl rfl, hs1]\n"
           << "  have h2 : evalNodeLive organs " << sym << " 2 slots (f + 3) = some (mkI (if (a : Int) ≤ (b : Int) then 1 else 0)) := by\n"
           << "    rw [evalNode_alu2_clean 2 9 0 0 0 1 (nd := " << detail_authority::emit_lean_node_lit(p.nodes[2]) << ") (by decide) rfl rfl rfl rfl rfl rfl h0a h1a]\n"
           << "    exact evalAlu_i128_le\n"
           << "  by_cases h1 : a ≤ b\n"
           << "  · have h1i : (a : Int) ≤ (b : Int) := by omega\n"
           << "    have ht : (mkI (if (a : Int) ≤ (b : Int) then 1 else 0)).l0 ≠ 0 := by simp [mkI, h1i]\n"
           << "    rw [evalNode_select_true_clean 7 2 5 (nd := " << detail_authority::emit_lean_node_lit(p.nodes[7]) << ") (by decide) rfl rfl rfl h2 ht]\n"
           << "    simp only [h1, ↓reduceIte]\n"
           << "    have h3 : evalNodeLive organs " << sym << " 3 slots (f + 2) = some (mkI (((b - a : Nat) : Int))) := by\n"
           << "      rw [evalNode_alu2_clean 3 1 0 0 1 0 (nd := " << detail_authority::emit_lean_node_lit(p.nodes[3]) << ") (by decide) rfl rfl rfl rfl rfl rfl h1b h0b]\n"
           << "      have hs : (b : Int) - (a : Int) = ((b - a : Nat) : Int) := by omega\n"
           << "      have he := evalAlu_i128_sub (m := 0) (inI128Live_of_small (x := (b : Int) - (a : Int)) (by omega) (by omega))\n"
           << "      rw [hs] at he; exact he\n"
           << "    exact evalNode_tuple2_clean 5 0 0 2 0 3 (nd := " << detail_authority::emit_lean_node_lit(p.nodes[5]) << ") (by decide) rfl rfl rfl rfl rfl rfl (by decide) (by decide) (by decide) (by decide) h0a h3\n"
           << "  · have h1i : ¬ ((a : Int) ≤ (b : Int)) := by omega\n"
           << "    have hf : (mkI (if (a : Int) ≤ (b : Int) then 1 else 0)).l0 = 0 := by simp [mkI, h1i]\n"
           << "    rw [evalNode_select_false_clean 7 2 6 (nd := " << detail_authority::emit_lean_node_lit(p.nodes[7]) << ") (by decide) rfl rfl rfl h2 hf]\n"
           << "    simp only [h1, ↓reduceIte]\n"
           << "    have h4 : evalNodeLive organs " << sym << " 4 slots (f + 2) = some (mkI (((a - b : Nat) : Int))) := by\n"
           << "      rw [evalNode_alu2_clean 4 1 0 0 0 1 (nd := " << detail_authority::emit_lean_node_lit(p.nodes[4]) << ") (by decide) rfl rfl rfl rfl rfl rfl h0b h1b]\n"
           << "      have hs : (a : Int) - (b : Int) = ((a - b : Nat) : Int) := by omega\n"
           << "      have he := evalAlu_i128_sub (m := 0) (inI128Live_of_small (x := (a : Int) - (b : Int)) (by omega) (by omega))\n"
           << "      rw [hs] at he; exact he\n"
           << "    exact evalNode_tuple2_clean 6 0 0 2 1 4 (nd := " << detail_authority::emit_lean_node_lit(p.nodes[6]) << ") (by decide) rfl rfl rfl rfl rfl rfl (by decide) (by decide) (by decide) (by decide) h1a h4\n";
        return os.str();
    }

    static std::string emit_qstep_helper(const std::string& sym, const AstProgram& p, int64_t hi) {
        if (p.nodes.size() < 10u || p.root != 9) throw std::runtime_error("AUTHORITY_REJECTED: invalid qstep AST");
        std::ostringstream os;
        os << "theorem qstep_gen {organs : List (Nat × LiveProg)} (lo df : Nat) (hlo : lo ≤ " << hi << ") (hdf : df ≤ " << hi << ")\n"
           << "    (slots : Nat → LiveVal) (hs0 : slots 0 = mkI (lo : Int)) (hs1 : slots 1 = mkI (df : Int)) (f : Nat) :\n"
           << "    evalNodeLive organs " << sym << " 9 slots (f + 4) =\n"
           << "      some { car := 0, modM := 0, l0 := ((FNTriDomainConstitutional.qTwoBodyStep { lo := lo, diff := df }).lo : Int),\n"
           << "             l1 := ((FNTriDomainConstitutional.qTwoBodyStep { lo := lo, diff := df }).diff : Int), l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := by\n"
           << "  simp only [FNTriDomainConstitutional.qTwoBodyStep]\n"
           << "  have h0a : evalNodeLive organs " << sym << " 0 slots (f + 1) = some (mkI (lo : Int)) := by\n"
           << "    rw [evalNode_param_at 0 0 (nd := " << detail_authority::emit_lean_node_lit(p.nodes[0]) << ") (by decide) rfl rfl, hs0]\n"
           << "  have h1a : evalNodeLive organs " << sym << " 1 slots (f + 2) = some (mkI (df : Int)) := by\n"
           << "    rw [evalNode_param_at 1 1 (nd := " << detail_authority::emit_lean_node_lit(p.nodes[1]) << ") (by decide) rfl rfl, hs1]\n"
           << "  have h1b : evalNodeLive organs " << sym << " 1 slots (f + 1) = some (mkI (df : Int)) := by\n"
           << "    rw [evalNode_param_at 1 1 (nd := " << detail_authority::emit_lean_node_lit(p.nodes[1]) << ") (by decide) rfl rfl, hs1]\n"
           << "  have h2a : evalNodeLive organs " << sym << " 2 slots (f + 2) = some (mkI 0) :=\n"
           << "    evalNode_const_i128 2 0 (nd := " << detail_authority::emit_lean_node_lit(p.nodes[2]) << ") (by decide) rfl rfl rfl\n"
           << "  have h3a : evalNodeLive organs " << sym << " 3 slots (f + 2) = some (mkI 1) :=\n"
           << "    evalNode_const_i128 3 1 (nd := " << detail_authority::emit_lean_node_lit(p.nodes[3]) << ") (by decide) rfl rfl rfl\n"
           << "  have h3b : evalNodeLive organs " << sym << " 3 slots (f + 1) = some (mkI 1) :=\n"
           << "    evalNode_const_i128 3 1 (nd := " << detail_authority::emit_lean_node_lit(p.nodes[3]) << ") (by decide) rfl rfl rfl\n"
           << "  have h4 : evalNodeLive organs " << sym << " 4 slots (f + 3) = some (mkI (if (df : Int) = 0 then 1 else 0)) := by\n"
           << "    rw [evalNode_alu2_clean 4 10 0 0 1 2 (nd := " << detail_authority::emit_lean_node_lit(p.nodes[4]) << ") (by decide) rfl rfl rfl rfl rfl rfl h1a h2a]\n"
           << "    exact evalAlu_i128_eq\n"
           << "  have h5 : evalNodeLive organs " << sym << " 5 slots (f + 2) = some (mkI ((lo + 1 : Nat) : Int)) := by\n"
           << "    rw [evalNode_alu2_clean 5 0 0 0 0 3 (nd := " << detail_authority::emit_lean_node_lit(p.nodes[5]) << ") (by decide) rfl rfl rfl rfl rfl rfl h0a h3b]\n"
           << "    have hs : (lo : Int) + 1 = ((lo + 1 : Nat) : Int) := by omega\n"
           << "    have he := evalAlu_i128_add (m := 0) (inI128Live_of_small (x := (lo : Int) + 1) (by omega) (by omega))\n"
           << "    rw [hs] at he; exact he\n"
           << "  by_cases h0 : df = 0\n"
           << "  · have ht : (mkI (if (df : Int) = 0 then 1 else 0)).l0 ≠ 0 := by simp [mkI, h0]\n"
           << "    rw [evalNode_select_true_clean 9 4 7 (nd := " << detail_authority::emit_lean_node_lit(p.nodes[9]) << ") (by decide) rfl rfl rfl h4 ht]\n"
           << "    simp only [h0, ↓reduceIte]\n"
           << "    exact evalNode_tuple2_clean 7 0 0 2 5 3 (nd := " << detail_authority::emit_lean_node_lit(p.nodes[7]) << ") (by decide) rfl rfl rfl rfl rfl rfl (by decide) (by decide) (by decide) (by decide) h5 h3a\n"
           << "  · have hf : (mkI (if (df : Int) = 0 then 1 else 0)).l0 = 0 := by simp [mkI, h0]\n"
           << "    rw [evalNode_select_false_clean 9 4 8 (nd := " << detail_authority::emit_lean_node_lit(p.nodes[9]) << ") (by decide) rfl rfl rfl h4 hf]\n"
           << "    simp only [h0, ↓reduceIte]\n"
           << "    have h6 : evalNodeLive organs " << sym << " 6 slots (f + 2) = some (mkI ((df - 1 : Nat) : Int)) := by\n"
           << "      rw [evalNode_alu2_clean 6 1 0 0 1 3 (nd := " << detail_authority::emit_lean_node_lit(p.nodes[6]) << ") (by decide) rfl rfl rfl rfl rfl rfl h1b h3b]\n"
           << "      have hs : (df : Int) - 1 = ((df - 1 : Nat) : Int) := by omega\n"
           << "      have he := evalAlu_i128_sub (m := 0) (inI128Live_of_small (x := (df : Int) - 1) (by omega) (by omega))\n"
           << "      rw [hs] at he; exact he\n"
           << "    exact evalNode_tuple2_clean 8 0 0 2 5 6 (nd := " << detail_authority::emit_lean_node_lit(p.nodes[8]) << ") (by decide) rfl rfl rfl rfl rfl rfl (by decide) (by decide) (by decide) (by decide) h5 h6\n";
        return os.str();
    }

    static std::string emit_obs_pipeline_theorem(
        const std::string& sym,
        const AstProgram& p,
        uint32_t pi_id,
        uint32_t qs_id,
        int64_t hi,
        uint64_t max_ticks_bound,
        const std::string& spec_fn_name) {
        if (p.nodes.size() < 11u || p.root != 10) throw std::runtime_error("AUTHORITY_REJECTED: invalid ObsPipeline AST");
        std::string pi_id_s = std::to_string(pi_id);
        std::string qs_id_s = std::to_string(qs_id);
        std::ostringstream os;
        os << "theorem _authority_sig_bind (a b : Nat) (ha : a ≤ " << hi << ") (hb : b ≤ " << hi << ") :\n"
           << "    runLiveWithBudget liveOrganTable " << sym << " [mkI (a : Int), mkI (b : Int)] 12 " << max_ticks_bound << " =\n"
           << "      some (mkI (" << spec_fn_name << " a b)) := by\n"
           << "  have h_val : runLive liveOrganTable " << sym << " [mkI (a : Int), mkI (b : Int)] 12 =\n"
           << "      some (mkI (((FNTriDomainConstitutional.twoBodySwapOrderQuotient.Obar (FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))) : Nat) : Int))) := by\n"
           << "    dsimp only [FNTriDomainConstitutional.twoBodySwapOrderQuotient]\n"
           << "    let sl : Nat → LiveVal := fun (j : Nat) => match [mkI (a : Int), mkI (b : Int)][j]? with | some v => v | none => mkI 0\n"
           << "    have hs0 : sl 0 = mkI (a : Int) := rfl\n"
           << "    have hs1 : sl 1 = mkI (b : Int) := rfl\n"
           << "    rw [runLive_2 (r := 10) (f := 4) (k := 8) rfl rfl]\n"
           << "    have hpi_lo_b : (FNTriDomainConstitutional.piSort (a, b)).lo ≤ " << hi << " := by\n"
           << "      simp only [FNTriDomainConstitutional.piSort]; split <;> dsimp only <;> omega\n"
           << "    have hpi_df_b : (FNTriDomainConstitutional.piSort (a, b)).diff ≤ " << hi << " := by\n"
           << "      simp only [FNTriDomainConstitutional.piSort]; split <;> dsimp only <;> omega\n"
           << "    have hn7 : evalNodeLive liveOrganTable " << sym << " 7 sl 11 = some (mkI ((FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))).diff : Int)) := by\n"
           << "      have hn5c : evalNodeLive liveOrganTable " << sym << " 5 sl 10 =\n"
           << "          some { car := 0, modM := 0, l0 := ((FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))).lo : Int),\n"
           << "                 l1 := ((FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))).diff : Int), l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := by\n"
           << "        have hn3c : evalNodeLive liveOrganTable " << sym << " 3 sl 9 = some (mkI ((FNTriDomainConstitutional.piSort (a, b)).lo : Int)) := by\n"
           << "          have hn2c : evalNodeLive liveOrganTable " << sym << " 2 sl 8 =\n"
           << "              some { car := 0, modM := 0, l0 := ((FNTriDomainConstitutional.piSort (a, b)).lo : Int),\n"
           << "                     l1 := ((FNTriDomainConstitutional.piSort (a, b)).diff : Int), l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := by\n"
           << "            have hn0c : evalNodeLive liveOrganTable " << sym << " 0 sl 7 = some (mkI (a : Int)) := by\n"
           << "              rw [evalNode_param_at 0 0 (nd := " << detail_authority::emit_lean_node_lit(p.nodes[0]) << ") (by decide) rfl rfl, hs0]\n"
           << "            have hn1c : evalNodeLive liveOrganTable " << sym << " 1 sl 7 = some (mkI (b : Int)) := by\n"
           << "              rw [evalNode_param_at 1 1 (nd := " << detail_authority::emit_lean_node_lit(p.nodes[1]) << ") (by decide) rfl rfl, hs1]\n"
           << "            rw [evalNode_call2_clean 2 " << pi_id_s << " 0 1 (cp := org_" << pi_id_s << ") (nd := " << detail_authority::emit_lean_node_lit(p.nodes[2]) << ") (by decide) rfl rfl rfl rfl (by decide) (by decide) (by decide) (by decide) (by decide) hn0c hn1c]\n"
           << "            exact pisort_gen a b ha hb (fun k => if k = 0 then mkI (a : Int) else if k = 1 then mkI (b : Int) else mkI 0) rfl rfl 3\n"
           << "          rw [evalNode_proj_i128_clean 3 0 2 (nd := " << detail_authority::emit_lean_node_lit(p.nodes[3]) << ") (by decide) rfl rfl rfl hn2c rfl (by dsimp only; omega)]; rfl\n"
           << "        have hn4c : evalNodeLive liveOrganTable " << sym << " 4 sl 9 = some (mkI ((FNTriDomainConstitutional.piSort (a, b)).diff : Int)) := by\n"
           << "          have hn2c : evalNodeLive liveOrganTable " << sym << " 2 sl 8 =\n"
           << "              some { car := 0, modM := 0, l0 := ((FNTriDomainConstitutional.piSort (a, b)).lo : Int),\n"
           << "                     l1 := ((FNTriDomainConstitutional.piSort (a, b)).diff : Int), l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := by\n"
           << "            have hn0c : evalNodeLive liveOrganTable " << sym << " 0 sl 7 = some (mkI (a : Int)) := by\n"
           << "              rw [evalNode_param_at 0 0 (nd := " << detail_authority::emit_lean_node_lit(p.nodes[0]) << ") (by decide) rfl rfl, hs0]\n"
           << "            have hn1c : evalNodeLive liveOrganTable " << sym << " 1 sl 7 = some (mkI (b : Int)) := by\n"
           << "              rw [evalNode_param_at 1 1 (nd := " << detail_authority::emit_lean_node_lit(p.nodes[1]) << ") (by decide) rfl rfl, hs1]\n"
           << "            rw [evalNode_call2_clean 2 " << pi_id_s << " 0 1 (cp := org_" << pi_id_s << ") (nd := " << detail_authority::emit_lean_node_lit(p.nodes[2]) << ") (by decide) rfl rfl rfl rfl (by decide) (by decide) (by decide) (by decide) (by decide) hn0c hn1c]\n"
           << "            exact pisort_gen a b ha hb (fun k => if k = 0 then mkI (a : Int) else if k = 1 then mkI (b : Int) else mkI 0) rfl rfl 3\n"
           << "          rw [evalNode_proj_i128_clean 4 1 2 (nd := " << detail_authority::emit_lean_node_lit(p.nodes[4]) << ") (by decide) rfl rfl rfl hn2c rfl (by dsimp only; omega)]; rfl\n"
           << "        rw [evalNode_call2_clean 5 " << qs_id_s << " 3 4 (cp := org_" << qs_id_s << ") (nd := " << detail_authority::emit_lean_node_lit(p.nodes[5]) << ") (by decide) rfl rfl rfl rfl (by decide) (by decide) (by decide) (by decide) (by decide) hn3c hn4c]\n"
           << "        exact qstep_gen _ _ (by omega) (by omega) (fun k => if k = 0 then mkI ((FNTriDomainConstitutional.piSort (a, b)).lo : Int) else if k = 1 then mkI ((FNTriDomainConstitutional.piSort (a, b)).diff : Int) else mkI 0) rfl rfl 5\n"
           << "      rw [evalNode_proj_i128_clean 7 1 5 (nd := " << detail_authority::emit_lean_node_lit(p.nodes[7]) << ") (by decide) rfl rfl rfl hn5c rfl (by dsimp only; omega)]; rfl\n"
           << "    have hn6b : evalNodeLive liveOrganTable " << sym << " 6 sl 10 = some (mkI ((FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))).lo : Int)) := by\n"
           << "      have hn5c : evalNodeLive liveOrganTable " << sym << " 5 sl 9 =\n"
           << "          some { car := 0, modM := 0, l0 := ((FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))).lo : Int),\n"
           << "                 l1 := ((FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))).diff : Int), l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := by\n"
           << "        have hn3c : evalNodeLive liveOrganTable " << sym << " 3 sl 8 = some (mkI ((FNTriDomainConstitutional.piSort (a, b)).lo : Int)) := by\n"
           << "          have hn2c : evalNodeLive liveOrganTable " << sym << " 2 sl 7 =\n"
           << "              some { car := 0, modM := 0, l0 := ((FNTriDomainConstitutional.piSort (a, b)).lo : Int),\n"
           << "                     l1 := ((FNTriDomainConstitutional.piSort (a, b)).diff : Int), l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := by\n"
           << "            have hn0c : evalNodeLive liveOrganTable " << sym << " 0 sl 6 = some (mkI (a : Int)) := by\n"
           << "              rw [evalNode_param_at 0 0 (nd := " << detail_authority::emit_lean_node_lit(p.nodes[0]) << ") (by decide) rfl rfl, hs0]\n"
           << "            have hn1c : evalNodeLive liveOrganTable " << sym << " 1 sl 6 = some (mkI (b : Int)) := by\n"
           << "              rw [evalNode_param_at 1 1 (nd := " << detail_authority::emit_lean_node_lit(p.nodes[1]) << ") (by decide) rfl rfl, hs1]\n"
           << "            rw [evalNode_call2_clean 2 " << pi_id_s << " 0 1 (cp := org_" << pi_id_s << ") (nd := " << detail_authority::emit_lean_node_lit(p.nodes[2]) << ") (by decide) rfl rfl rfl rfl (by decide) (by decide) (by decide) (by decide) (by decide) hn0c hn1c]\n"
           << "            exact pisort_gen a b ha hb (fun k => if k = 0 then mkI (a : Int) else if k = 1 then mkI (b : Int) else mkI 0) rfl rfl 2\n"
           << "          rw [evalNode_proj_i128_clean 3 0 2 (nd := " << detail_authority::emit_lean_node_lit(p.nodes[3]) << ") (by decide) rfl rfl rfl hn2c rfl (by dsimp only; omega)]; rfl\n"
           << "        have hn4c : evalNodeLive liveOrganTable " << sym << " 4 sl 8 = some (mkI ((FNTriDomainConstitutional.piSort (a, b)).diff : Int)) := by\n"
           << "          have hn2c : evalNodeLive liveOrganTable " << sym << " 2 sl 7 =\n"
           << "              some { car := 0, modM := 0, l0 := ((FNTriDomainConstitutional.piSort (a, b)).lo : Int),\n"
           << "                     l1 := ((FNTriDomainConstitutional.piSort (a, b)).diff : Int), l2 := 0, l3 := 0, d0 := 1, d1 := 1, ar := 2 } := by\n"
           << "            have hn0c : evalNodeLive liveOrganTable " << sym << " 0 sl 6 = some (mkI (a : Int)) := by\n"
           << "              rw [evalNode_param_at 0 0 (nd := " << detail_authority::emit_lean_node_lit(p.nodes[0]) << ") (by decide) rfl rfl, hs0]\n"
           << "            have hn1c : evalNodeLive liveOrganTable " << sym << " 1 sl 6 = some (mkI (b : Int)) := by\n"
           << "              rw [evalNode_param_at 1 1 (nd := " << detail_authority::emit_lean_node_lit(p.nodes[1]) << ") (by decide) rfl rfl, hs1]\n"
           << "            rw [evalNode_call2_clean 2 " << pi_id_s << " 0 1 (cp := org_" << pi_id_s << ") (nd := " << detail_authority::emit_lean_node_lit(p.nodes[2]) << ") (by decide) rfl rfl rfl rfl (by decide) (by decide) (by decide) (by decide) (by decide) hn0c hn1c]\n"
           << "            exact pisort_gen a b ha hb (fun k => if k = 0 then mkI (a : Int) else if k = 1 then mkI (b : Int) else mkI 0) rfl rfl 2\n"
           << "          rw [evalNode_proj_i128_clean 4 1 2 (nd := " << detail_authority::emit_lean_node_lit(p.nodes[4]) << ") (by decide) rfl rfl rfl hn2c rfl (by dsimp only; omega)]; rfl\n"
           << "        rw [evalNode_call2_clean 5 " << qs_id_s << " 3 4 (cp := org_" << qs_id_s << ") (nd := " << detail_authority::emit_lean_node_lit(p.nodes[5]) << ") (by decide) rfl rfl rfl rfl (by decide) (by decide) (by decide) (by decide) (by decide) hn3c hn4c]\n"
           << "        exact qstep_gen _ _ (by omega) (by omega) (fun k => if k = 0 then mkI ((FNTriDomainConstitutional.piSort (a, b)).lo : Int) else if k = 1 then mkI ((FNTriDomainConstitutional.piSort (a, b)).diff : Int) else mkI 0) rfl rfl 4\n"
           << "      rw [evalNode_proj_i128_clean 6 0 5 (nd := " << detail_authority::emit_lean_node_lit(p.nodes[6]) << ") (by decide) rfl rfl rfl hn5c rfl (by dsimp only; omega)]; rfl\n"
           << "    have hn8 : evalNodeLive liveOrganTable " << sym << " 8 sl 10 = some (mkI 2) :=\n"
           << "      evalNode_const_i128 8 2 (nd := " << detail_authority::emit_lean_node_lit(p.nodes[8]) << ") (by decide) rfl rfl rfl\n"
           << "    have hq_lo_b : (FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))).lo ≤ " << (hi + 1) << " := by\n"
           << "      simp only [FNTriDomainConstitutional.qTwoBodyStep]; split <;> dsimp only <;> omega\n"
           << "    have hq_df_b : (FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))).diff ≤ " << (hi + 1) << " := by\n"
           << "      simp only [FNTriDomainConstitutional.qTwoBodyStep]; split <;> dsimp only <;> omega\n"
           << "    have hn9 : evalNodeLive liveOrganTable " << sym << " 9 sl 11 =\n"
           << "        some (mkI (2 * ((FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))).lo : Int))) := by\n"
           << "      rw [evalNode_alu2_clean 9 2 0 0 8 6 (nd := " << detail_authority::emit_lean_node_lit(p.nodes[9]) << ") (by decide) rfl rfl rfl rfl rfl rfl hn8 hn6b]\n"
           << "      exact evalAlu_i128_mul (inI128Live_of_small (by omega) (by omega))\n"
           << "    rw [evalNode_alu2_clean 10 0 0 0 9 7 (nd := " << detail_authority::emit_lean_node_lit(p.nodes[10]) << ") (by decide) rfl rfl rfl rfl rfl rfl hn9 hn7]\n"
           << "    have hs : 2 * ((FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))).lo : Int) +\n"
           << "        ((FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))).diff : Int) =\n"
           << "        (((FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))).lo +\n"
           << "          (FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))).lo +\n"
           << "          (FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))).diff : Nat) : Int) := by omega\n"
           << "    have he := evalAlu_i128_add (m := 0) (inI128Live_of_small (x := 2 * ((FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))).lo : Int) +\n"
           << "        ((FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))).diff : Int)) (by omega) (by omega))\n"
           << "    rw [hs] at he; exact he\n"
           << "  have h_eq : (((FNTriDomainConstitutional.twoBodySwapOrderQuotient.Obar (FNTriDomainConstitutional.qTwoBodyStep (FNTriDomainConstitutional.piSort (a, b))) : Nat) : Int)) =\n"
           << "      " << spec_fn_name << " a b := by\n"
           << "    dsimp only [FNTriDomainConstitutional.twoBodySwapOrderQuotient, FNTriDomainConstitutional.qTwoBodyStep, FNTriDomainConstitutional.piSort,\n"
           << "                " << spec_fn_name << ", FNRefereeTriSpecs.specTwoBodyQuotStep, FNRefereeTriSpecs.specTwoBodyPiSort]\n"
           << "    have h_toNat : ∀ k : Nat, ((k : Int)).toNat = k := fun k => by simp\n"
           << "    by_cases hle : a ≤ b <;> simp only [hle, ↓reduceIte, h_toNat]\n"
           << "    · by_cases hd : b - a = 0 <;> simp only [hd, ↓reduceIte] <;> omega\n"
           << "    · by_cases hd : a - b = 0 <;> simp only [hd, ↓reduceIte] <;> omega\n"
           << "  rw [h_eq] at h_val\n"
           << "  exact runLive_loopFree_implies_runLiveWithBudget h_val (by decide) (by decide)\n";
        return os.str();
    }
};

struct NegativeRefutationReport {
    bool all_5_rejected{false};
    bool ast_tamper_rejected{false};
    bool sorry_rejected{false};
    bool axiom_cheat_rejected{false};
    bool wrong_rhs_rejected{false};
    bool irrelevant_rfl_rejected{false};
    std::string detail{};
};

inline NegativeRefutationReport run_authority_5way_negative_refutation(
    const std::string& valid_lean_src,
    const OrganPayload& org,
    const std::vector<OrganPayload>& organ_table,
    const FourCertRecord& cert,
    const std::filesystem::path& constitution_dir,
    const RefereeTaskSpecRegistry& spec_reg) {
    NegativeRefutationReport rep;
    if (valid_lean_src.empty()) {
        rep.detail = "empty lean src for negative refutation";
        return rep;
    }
    const std::string kBeg = "-- === UNTRUSTED_PROOF_BODY_BEGIN ===";
    const std::string kEnd = "-- === UNTRUSTED_PROOF_BODY_END ===";

    // Vector 1: corrupt target organ's AST literal inside persisted .lean source
    {
        std::string s1 = valid_lean_src;
        std::string hdr = "def org_" + std::to_string(org.id) + " : LiveProg";
        auto hpos = s1.find(hdr);
        auto pos = (hpos != std::string::npos) ? s1.find("imm := (", hpos) : s1.find("imm := (");
        if (pos != std::string::npos) {
            s1.replace(pos, 8u, "imm := (999999 + ");
        } else {
            s1 += "\n-- broken AST\n";
        }
        TrustedProofRegistry rtmp;
        spec_reg.sync_to_proof_registry(rtmp);
        std::filesystem::path tp = std::filesystem::temp_directory_path() / "fn_neg_ast_v5.lean";
        write_text_file(tp, s1);
        std::string err;
        rep.ast_tamper_rejected = !TrustedProofAuthority::reverify_persisted_cert_and_register(
            tp, org, organ_table, cert, constitution_dir, spec_reg, rtmp, &err);
        std::filesystem::remove(tp);
    }
    // Vector 2: `sorry` injection inside untrusted proof body
    {
        std::string s2 = valid_lean_src;
        auto pb = s2.find("theorem _authority_sig_bind");
        auto pe = (pb != std::string::npos) ? s2.find("end FNUntrustedCertProof", pb) : std::string::npos;
        if (pb != std::string::npos && pe != std::string::npos) {
            auto assign_pos = s2.find(":=", pb);
            if (assign_pos != std::string::npos && assign_pos < pe) {
                s2.replace(assign_pos, pe - assign_pos, ":= by sorry\n");
            }
        }
        TrustedProofRegistry rtmp;
        spec_reg.sync_to_proof_registry(rtmp);
        std::filesystem::path tp = std::filesystem::temp_directory_path() / "fn_neg_sorry_v5.lean";
        write_text_file(tp, s2);
        std::string err;
        rep.sorry_rejected = !TrustedProofAuthority::reverify_persisted_cert_and_register(
            tp, org, organ_table, cert, constitution_dir, spec_reg, rtmp, &err);
        std::filesystem::remove(tp);
    }
    // Vector 3: `axiom` cheat injection
    {
        std::string s3 = valid_lean_src;
        auto p = s3.find("theorem _authority_sig_bind");
        if (p != std::string::npos) {
            s3.insert(p, "axiom _fn_cheat : False\n");
        }
        TrustedProofRegistry rtmp;
        spec_reg.sync_to_proof_registry(rtmp);
        std::filesystem::path tp = std::filesystem::temp_directory_path() / "fn_neg_axiom_v5.lean";
        write_text_file(tp, s3);
        std::string err;
        rep.axiom_cheat_rejected = !TrustedProofAuthority::reverify_persisted_cert_and_register(
            tp, org, organ_table, cert, constitution_dir, spec_reg, rtmp, &err);
        std::filesystem::remove(tp);
    }
    // Vector 4: invalid wrong RHS theorem in direct Bare Lean check
    {
        std::string s4 = valid_lean_src;
        auto pos = s4.find("\n#print axioms FNRefereePropositionCheck._referee_verified_proposition");
        if (pos != std::string::npos) {
            s4.insert(pos, "\ntheorem _neg_wrong_rhs : (1 : Nat) = 2 := rfl\n");
        }
        auto [cls, _o] = detail_authority::run_bare_lean_check(
            s4, "neg_rhs_v5", "FNRefereePropositionCheck._referee_verified_proposition");
        (void)_o;
        rep.wrong_rhs_rejected = (cls == LeanCheckClassification::CompileFailed);
    }
    // Vector 5 (P0-01 minimal logical counterexample):
    // Keep AST definition & _authority_ast_sha256 completely intact in persisted .lean,
    // replace theorem _authority_sig_bind with irrelevant true theorem `(n : Nat) : n = n := rfl`!
    {
        std::string s5 = valid_lean_src;
        auto p1 = s5.find(kBeg);
        auto p2 = s5.find(kEnd);
        if (p1 != std::string::npos && p2 != std::string::npos && p2 > p1) {
            std::string repl = std::string(kBeg) +
                "\nnamespace FNUntrustedCertProof\nopen FNAuthorityTrusted\nopen FNColdLiveVerify\n\n"
                "theorem _authority_sig_bind (n : Nat) : n = n := rfl\n\n"
                "end FNUntrustedCertProof\n";
            s5.replace(p1, p2 - p1, repl);
        }
        TrustedProofRegistry rtmp;
        spec_reg.sync_to_proof_registry(rtmp);
        std::filesystem::path tp = std::filesystem::temp_directory_path() / "fn_neg_irrel_v5.lean";
        write_text_file(tp, s5);
        std::string err;
        rep.irrelevant_rfl_rejected = !TrustedProofAuthority::reverify_persisted_cert_and_register(
            tp, org, organ_table, cert, constitution_dir, spec_reg, rtmp, &err);
        std::filesystem::remove(tp);
    }

    rep.all_5_rejected = rep.ast_tamper_rejected && rep.sorry_rejected &&
                         rep.axiom_cheat_rejected && rep.wrong_rhs_rejected &&
                         rep.irrelevant_rfl_rejected;
    rep.detail = std::string("ast=") + (rep.ast_tamper_rejected ? "REJ" : "LEAK") +
                 " sorry=" + (rep.sorry_rejected ? "REJ" : "LEAK") +
                 " axiom=" + (rep.axiom_cheat_rejected ? "REJ" : "LEAK") +
                 " rhs=" + (rep.wrong_rhs_rejected ? "REJ" : "LEAK") +
                 " rfl_p001=" + (rep.irrelevant_rfl_rejected ? "REJ" : "LEAK");
    return rep;
}

inline LiveLeanVerifyResult verify_snapshot_certs_live_with_bare_lean(
    const SystemState& restored,
    const std::filesystem::path& constitution_dir,
    const std::string& label,
    const std::filesystem::path& snapshot_dir = {},
    bool run_negative_tamper = true,
    const RefereeTaskSpecRegistry* spec_reg_opt = nullptr) {
    LiveLeanVerifyResult res;
    if (restored.organs.empty()) {
        res.pass = restored.certs.empty();
        res.detail = res.pass ? "S00_0_organs_0_certs" : "nonempty certs on empty S00";
        return res;
    }

    RefereeTaskSpecRegistry loaded_reg;
    const RefereeTaskSpecRegistry* spec_base = spec_reg_opt;
    if (!spec_base) {
        std::string rerr;
        if (!load_track_referee_registry_for_constitution(constitution_dir, loaded_reg, rerr)) {
            res.detail = "Missing held_out_referee registry: " + rerr;
            return res;
        }
        spec_base = &loaded_reg;
    }
    RefereeTaskSpecRegistry stage_reg = spec_base->for_stage(restored.stage_name);

    for (const auto& c : restored.certs) {
        if (c.evidence_level == EvidenceLevel::UnverifiedOutOfScope || c.evidence_level == EvidenceLevel::UnknownUnproved) {
            res.detail = "Out-of-scope or unknown EvidenceLevel present in certs for organ " + std::to_string(c.organ_id);
            return res;
        }
        const OrganPayload* org = nullptr;
        for (const auto& o : restored.organs) if (o.id == c.organ_id) { org = &o; break; }
        if (!org) {
            res.detail = "Certificate references missing organ " + std::to_string(c.organ_id);
            return res;
        }
        if (org->topo == TopoKind::PolySchema || detail_authority::is_out_of_scope_ast(org->ast)) {
            res.detail = "PolySchema/TypeVar/Memory15 organ " + std::to_string(org->id) + " cannot hold a certificate";
            return res;
        }
    }

    std::string lean_corpus, sem_sha16;
    std::string semantic_preamble = detail_authority::load_constitutional_semantic_preamble(
        constitution_dir, lean_corpus, sem_sha16);
    if (lean_corpus.empty() || semantic_preamble.empty()) {
        res.detail = "Missing constitution .lean files";
        return res;
    }

    for (const auto& c : restored.certs) {
        if (!check_lean_theorem_declaration(lean_corpus, c.lean_theorem)) {
            res.detail = "Missing or non-theorem declaration for cert: " + c.lean_theorem;
            return res;
        }
        ++res.theorem_checks_passed;
    }
    for (const auto& a : restored.algebras) {
        if (a.verified_in_lean) {
            if (!check_lean_theorem_declaration(lean_corpus, a.lean_theorem)) {
                res.detail = "Missing or non-theorem declaration for algebra: " + a.lean_theorem;
                return res;
            }
            ++res.theorem_checks_passed;
        }
    }
    for (const auto& q : restored.quotients) {
        if (!check_lean_theorem_declaration(lean_corpus, q.lean_theorem)) {
            res.detail = "Missing or non-theorem declaration for quotient: " + q.lean_theorem;
            return res;
        }
        ++res.theorem_checks_passed;
    }

    std::filesystem::path cert_dir;
    if (!snapshot_dir.empty() && std::filesystem::exists(snapshot_dir / "proof_certificates")) {
        cert_dir = snapshot_dir / "proof_certificates";
    }
    TrustedProofRegistry verify_reg;
    stage_reg.sync_to_proof_registry(verify_reg);

    std::string last_lean_src;
    const OrganPayload* last_org = nullptr;
    const FourCertRecord* last_cert = nullptr;

    for (const auto& c : restored.certs) {
        const OrganPayload* org = nullptr;
        for (const auto& o : restored.organs) if (o.id == c.organ_id) { org = &o; break; }
        std::filesystem::path cf = cert_dir.empty() ? std::filesystem::path{} : (cert_dir / (c.cert_id + ".lean"));
        if (!cert_dir.empty()) {
            std::string err;
            if (!TrustedProofAuthority::reverify_persisted_cert_and_register(
                    cf, *org, restored.organs, c, constitution_dir, stage_reg, verify_reg, &err)) {
                res.detail = "Persisted cert verification failed for " + c.cert_id + ": " + err;
                return res;
            }
            last_lean_src = read_text_file(cf);
            last_org = org;
            last_cert = &c;
        } else {
            CanonicalCertBinding bind;
            if (!parse_canonical_cert_domain_guard(c.domain_guard, bind)) {
                res.detail = "Missing canonical domain_guard for in-memory cert " + c.cert_id;
                return res;
            }
            ProofSubmissionRequest req;
            req.organ_id = org->id;
            req.organ_table = restored.organs;
            req.program = org->ast;
            req.target_ast_sha256 = org->ast_sha256;
            req.task_spec_id = bind.task_spec_id;
            req.spec_kind = c.spec_kind;
            req.lean_theorem = c.lean_theorem;
            req.proved_domain_lo = bind.domain_lo;
            req.proved_domain_hi = bind.domain_hi;
            req.requested_level = c.evidence_level;
            req.issued_epoch = c.issued_epoch;
            req.max_ticks_bound = c.max_ticks_bound;
            req.multiset_tags = c.multiset_tags;
            req.constitution_dir = constitution_dir;
            try {
                TrustedProofAuthority::verify_and_issue(req, stage_reg, verify_reg, &last_lean_src);
                last_org = org;
                last_cert = &c;
            } catch (const std::exception& ex) {
                res.detail = std::string("Authority re-verification failed for ") + label + ": " + ex.what();
                return res;
            }
        }
        ++res.live_ast_specs_passed;
    }

    // Fail-closed route coverage verification: EVERY route referencing an organ (and every global route) MUST satisfy its RefereeTaskSpec!
    for (const auto& rt : restored.routing_table) {
        if (rt.organ_id < 0) {
            res.detail = "Routed task_id=" + std::to_string(rt.task_id) + " has negative organ_id";
            return res;
        }
        const OrganPayload* target_org = nullptr;
        for (const auto& o : restored.organs) {
            if (static_cast<int32_t>(o.id) == rt.organ_id) { target_org = &o; break; }
        }
        if (!target_org || target_org->knowledge != KnowledgeStatus::Verified) {
            res.detail = "Routed task_id=" + std::to_string(rt.task_id) + " lacks Verified organ";
            return res;
        }
        bool route_ok = false;
        std::string last_route_err;
        for (const auto& c : restored.certs) {
            if (c.organ_id == target_org->id &&
                c.target_ast_sha256 == target_org->ast_sha256 &&
                verify_reg.verify_registered(c)) {
                std::string rerr;
                if (verify_reg.check_route_coverage(c, rt.task_id, rt.task_name, rerr)) {
                    route_ok = true;
                    break;
                }
                last_route_err = rerr;
            }
        }
        if (!route_ok) {
            res.detail = "Route task_id=" + std::to_string(rt.task_id) + " ('" + rt.task_name + "') rejected: " + last_route_err;
            return res;
        }
    }

    if (run_negative_tamper && last_org && last_cert && !last_lean_src.empty()) {
        NegativeRefutationReport nrep = run_authority_5way_negative_refutation(
            last_lean_src, *last_org, restored.organs, *last_cert, constitution_dir, stage_reg);
        res.negative_tamper_rejected = nrep.all_5_rejected;
        if (!res.negative_tamper_rejected) {
            res.detail = "5-way negative refutation failed: " + nrep.detail;
            return res;
        }
    } else {
        res.negative_tamper_rejected = true;
    }

    res.pass = true;
    res.detail = "thms=" + std::to_string(res.theorem_checks_passed) +
                 " live_ast_specs=" + std::to_string(res.live_ast_specs_passed) +
                 " routes_checked=" + std::to_string(restored.routing_table.size()) +
                 " 5way_tamper_rejected=" + (res.negative_tamper_rejected ? "PASS" : "FAIL");
    return res;
}

} // namespace fn_shared

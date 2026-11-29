#pragma once

#include "dsl_meta_vm.hpp"

#include <array>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <sys/wait.h>
#include <vector>

namespace fn_exp4 {

namespace fs = std::filesystem;

inline constexpr bool kMandate3SharedProofP0IntegrationBlockerActive = true;

inline std::string hmac_sha256_hex(const std::string& key, const std::string& msg) {
    std::array<uint8_t, 64> k_block{};
    if (key.size() > 64) {
        fn_shared::Sha256 hk;
        hk.update(reinterpret_cast<const uint8_t*>(key.data()), key.size());
        auto kh = hk.digest_bytes();
        std::memcpy(k_block.data(), kh.data(), kh.size());
    } else if (!key.empty()) {
        std::memcpy(k_block.data(), key.data(), key.size());
    }
    std::array<uint8_t, 64> ipad{};
    std::array<uint8_t, 64> opad{};
    for (size_t i = 0; i < 64; ++i) {
        ipad[i] = static_cast<uint8_t>(k_block[i] ^ 0x36u);
        opad[i] = static_cast<uint8_t>(k_block[i] ^ 0x5cu);
    }
    fn_shared::Sha256 inner;
    inner.update(ipad.data(), ipad.size());
    if (!msg.empty()) inner.update(reinterpret_cast<const uint8_t*>(msg.data()), msg.size());
    auto idig = inner.digest_bytes();
    fn_shared::Sha256 outer;
    outer.update(opad.data(), opad.size());
    outer.update(idig.data(), idig.size());
    return outer.digest_hex();
}

enum class LeanVerdict : uint8_t {
    VerifiedTheorem              = 0,
    LogicalCounterexampleRefuted = 1,
    ProofIncomplete              = 2,
    ResourceExhausted            = 3,
    ToolOrSyntaxFailure          = 4,
};

struct LeanRunOut {
    LeanVerdict verdict{LeanVerdict::ToolOrSyntaxFailure};
    int exit_code{-1};
    std::string raw_output{};
    uint64_t wall_ns{0};
};

inline LeanRunOut verify_bare_lean_file(const fs::path& lean_file) {
    LeanRunOut out;
    auto t0 = std::chrono::steady_clock::now();
    std::string lean_bin = fs::exists("/home/yaojunhe/.elan/bin/lean")
                               ? "/home/yaojunhe/.elan/bin/lean"
                               : "lean";
    std::string cmd = lean_bin + " -DwarningAsError=true \"" + lean_file.string() + "\" 2>&1";
    FILE* p = ::popen(cmd.c_str(), "r");
    if (!p) return out;
    std::array<char, 512> buf{};
    while (std::fgets(buf.data(), static_cast<int>(buf.size()), p)) out.raw_output += buf.data();
    int st = ::pclose(p);
    auto t1 = std::chrono::steady_clock::now();
    out.wall_ns = static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(t1 - t0).count());
    if (WIFEXITED(st)) out.exit_code = WEXITSTATUS(st);

    const std::string& o = out.raw_output;
    if (o.find("sorryAx") != std::string::npos || o.find("unsolved goals") != std::string::npos ||
        o.find("declaration uses 'sorry'") != std::string::npos) {
        out.verdict = LeanVerdict::ProofIncomplete;
    } else if (o.find("maximum recursion depth") != std::string::npos ||
               o.find("maximum number of heartbeats") != std::string::npos) {
        out.verdict = LeanVerdict::ResourceExhausted;
    } else if (o.find("Tactic `decide` proved that the proposition") != std::string::npos &&
               o.find("is false") != std::string::npos) {
        out.verdict = LeanVerdict::LogicalCounterexampleRefuted;
    } else if (out.exit_code == 0 && o.find("error:") == std::string::npos) {
        out.verdict = LeanVerdict::VerifiedTheorem;
    } else {
        out.verdict = LeanVerdict::ToolOrSyntaxFailure;
    }
    return out;
}

enum class Exp4EpistemicLevel : uint8_t {
    UnknownUnproved                         = 0,
    FiniteConformanceVerified               = 1,
    SurrogateProved_EmpiricalScopedVerified = 2,
    UniversalDomainProved                   = 3,
};

inline const char* epistemic_level_name(Exp4EpistemicLevel l) noexcept {
    switch (l) {
        case Exp4EpistemicLevel::UnknownUnproved: return "UnknownUnproved";
        case Exp4EpistemicLevel::FiniteConformanceVerified: return "FiniteConformanceVerified";
        case Exp4EpistemicLevel::SurrogateProved_EmpiricalScopedVerified: return "SurrogateProved_EmpiricalScopedVerified";
        case Exp4EpistemicLevel::UniversalDomainProved: return "UniversalDomainProved";
    }
    return "UnknownUnproved";
}

struct RefereeSpecEntry {
    uint32_t family_id{0};
    uint32_t task_idx{0};
    std::string spec_fn_name{};
    std::string spec_sha256{};
    int64_t domain_lo{0};
    int64_t domain_hi{0};
    uint64_t max_ticks_bound{kDefaultBTaskTicks};
    bool is_blackbox_surrogate_only{false};
};

struct AuthorityReceipt {
    std::string cert_id{};
    std::string target_ast_sha256{};
    std::string aux_ast_bundle_sha256{};
    std::string spec_sha256{};
    int64_t domain_lo{0};
    int64_t domain_hi{0};
    uint64_t max_ticks_bound{0};
    Exp4EpistemicLevel level{Exp4EpistemicLevel::UnknownUnproved};
    std::string lean_theorem_name{};
    std::string lean_file_rel{};
    std::string hmac_hex{};
    bool valid{false};
};

// Emit a complete Bare Lean 4.36.0 AST definition and total bounded evaluator (Core arithmetic + Mod + Select)
inline std::string emit_lean_prog_def(const ProgObj& p, const std::string& def_name) {
    std::ostringstream os;
    os << "def " << def_name << " : LiveProg := ⟨[\n";
    for (size_t i = 0; i < p.nodes.size(); ++i) {
        const auto& n = p.nodes[i];
        os << "  { op := " << static_cast<unsigned>(n.op)
           << ", subop := " << static_cast<unsigned>(n.subop)
           << ", carrier := " << static_cast<unsigned>(n.carrier)
           << ", modVal := " << n.modulus
           << ", imm := (" << n.imm_i64 << ")"
           << ", c0 := (" << n.ch[0] << ")"
           << ", c1 := (" << n.ch[1] << ")"
           << ", c2 := (" << n.ch[2] << ") }"
           << (i + 1 < p.nodes.size() ? "," : "") << "\n";
    }
    os << "], " << p.header.root_idx << "⟩\n";
    return os.str();
}

inline std::string emit_lean_ast_interpreter_preamble() {
    return
        "structure LiveNode where\n"
        "  op      : Nat\n"
        "  subop   : Nat\n"
        "  carrier : Nat\n"
        "  modVal  : Nat\n"
        "  imm     : Int\n"
        "  c0      : Int\n"
        "  c1      : Int\n"
        "  c2      : Int\n"
        "  deriving DecidableEq\n\n"
        "structure LiveProg where\n"
        "  nodes : List LiveNode\n"
        "  root  : Int\n"
        "  deriving DecidableEq\n\n"
        "def euclidMod (a b : Int) : Int :=\n"
        "  if b = 0 then 0 else a % b\n\n"
        "def evalAlu2 (subop : Nat) (car : Nat) (modVal : Nat) (x y : Int) : Int :=\n"
        "  let raw : Int :=\n"
        "    if subop = 0 then x + y\n"
        "    else if subop = 1 then x - y\n"
        "    else if subop = 2 then x * y\n"
        "    else if subop = 3 then (if y = 0 then 0 else x / y)\n"
        "    else if subop = 4 then (if y = 0 then 0 else x % y)\n"
        "    else if subop = 8 then (if x < y then 1 else 0)\n"
        "    else if subop = 9 then (if x ≤ y then 1 else 0)\n"
        "    else if subop = 10 then (if x = y then 1 else 0)\n"
        "    else if subop = 11 then (if x ≠ y then 1 else 0)\n"
        "    else 0\n"
        "  if car = 1 ∧ modVal > 0 then euclidMod raw (Int.ofNat modVal) else raw\n\n"
        "def getNode? (nodes : List LiveNode) (idx : Int) : Option LiveNode :=\n"
        "  if idx < 0 then none else nodes[idx.toNat]?\n\n"
        "def evalNode : Nat → List LiveNode → Int → Int → Option Int\n"
        "  | 0, _, _, _ => none\n"
        "  | fuel + 1, nodes, idx, xArg =>\n"
        "      match getNode? nodes idx with\n"
        "      | none => none\n"
        "      | some nd =>\n"
        "          if nd.op = 0 then some nd.imm\n"
        "          else if nd.op = 1 then some xArg\n"
        "          else if nd.op = 3 then do\n"
        "            let a ← evalNode fuel nodes nd.c0 xArg\n"
        "            let b ← evalNode fuel nodes nd.c1 xArg\n"
        "            some (evalAlu2 nd.subop nd.carrier nd.modVal a b)\n"
        "          else if nd.op = 7 then do\n"
        "            let c ← evalNode fuel nodes nd.c0 xArg\n"
        "            if c ≠ 0 then evalNode fuel nodes nd.c1 xArg else evalNode fuel nodes nd.c2 xArg\n"
        "          else none\n\n"
        "def evalProg (p : LiveProg) (xArg : Int) : Option Int :=\n"
        "  evalNode 32 p.nodes p.root xArg\n\n"
        "theorem mod_idem (a m : Int) (hm : 0 < m) : (a % m) % m = a % m :=\n"
        "  Int.emod_eq_of_lt (Int.emod_nonneg a (by omega)) (Int.emod_lt_of_pos a hm)\n\n";
}

class Exp4ProofAuthority {
public:
    Exp4ProofAuthority() {
        secret_.resize(32, 0);
        std::ifstream ur("/dev/urandom", std::ios::binary);
        if (ur.good()) ur.read(secret_.data(), 32);
    }

    void register_spec(const RefereeSpecEntry& s) {
        specs_[s.task_idx] = s;
    }

    const RefereeSpecEntry* find_spec(uint32_t task_idx) const noexcept {
        auto it = specs_.find(task_idx);
        return (it == specs_.end()) ? nullptr : &it->second;
    }

    // Read-only signature verification (sign_receipt is strictly PRIVATE!)
    bool verify_receipt(const AuthorityReceipt& r) const {
        if (!r.valid || r.hmac_hex.size() != 64u || r.spec_sha256.size() != 64u ||
            r.aux_ast_bundle_sha256.size() != 64u || r.target_ast_sha256.size() != 64u) {
            return false;
        }
        return r.hmac_hex == sign_receipt(r);
    }

    // P0-06 Real 5-AST Bare Lean Semiconjugacy Verifier:
    // Emits ALL 5 ASTs (f_hat, o_hat, pi, f_bar, o_bar) and Lean's AST interpreter `evalProg` into `.lean`.
    // 1. Attempts universal `(s : Int)` semiconjugacy + non-triviality proof -> SurrogateProved_EmpiricalScopedVerified.
    // 2. If universal fails, tests decidable bounded-domain semiconjugacy -> strictly capped at FiniteConformanceVerified!
    // 3. If bounded semiconjugacy FAILS (e.g. non-commuting fake quotient!), Bare Lean rejects -> valid = false!
    AuthorityReceipt prove_surrogate_quotient_r2_cleanroom(
        const ProgObj& f_hat,
        const ProgObj& o_hat,
        const ProgObj& pi,
        const ProgObj& f_bar,
        const ProgObj& o_bar,
        const std::vector<int64_t>& sample_states,
        const fs::path& cert_out_dir,
        uint32_t seq_id,
        const std::string& external_spec_sha = "") const {
        AuthorityReceipt r;
        r.cert_id = "cert_r2_surrogate_" + std::to_string(seq_id);
        r.target_ast_sha256 = canonical_prog_sha256(f_bar);
        r.aux_ast_bundle_sha256 = fn_shared::sha256_text_hex(
            canonical_prog_sha256(f_hat) + "|" + canonical_prog_sha256(o_hat) + "|" +
            canonical_prog_sha256(pi) + "|" + canonical_prog_sha256(f_bar) + "|" +
            canonical_prog_sha256(o_bar));
        r.spec_sha256 = external_spec_sha.empty()
                            ? fn_shared::sha256_text_hex("SURROGATE_5AST|" + r.aux_ast_bundle_sha256)
                            : external_spec_sha;
        r.max_ticks_bound = 32ULL;

        if (sample_states.size() < 2u) return r;
        int64_t lo = *std::min_element(sample_states.begin(), sample_states.end());
        int64_t hi = *std::max_element(sample_states.begin(), sample_states.end());
        r.domain_lo = lo;
        r.domain_hi = hi;

        // Locate non-triviality witness indices (s1 != s2 with pi(s1)==pi(s2) AND s3, s4 with pi(s3)!=pi(s4))
        MetaHandleArena arena;
        FuelStack fs(200000ULL);
        DualLedgerMeter m;
        int64_t w_s1 = 0, w_s2 = 0, w_s3 = 0, w_s4 = 0;
        bool found_coll = false, found_sep = false;
        std::vector<int64_t> pi_vals;
        for (size_t i = 0; i < sample_states.size(); ++i) {
            auto pv = eval_prog_obj(pi, {MetaValue::make_scalar(sample_states[i])}, {}, {}, arena, fs, m);
            if (pv.status != fn_shared::ExecStatus::Ok) return r;
            int64_t v = static_cast<int64_t>(pv.val.scalar.lanes[0]);
            for (size_t j = 0; j < i; ++j) {
                if (!found_coll && sample_states[j] != sample_states[i] && pi_vals[j] == v) {
                    w_s1 = sample_states[j]; w_s2 = sample_states[i]; found_coll = true;
                }
                if (!found_sep && pi_vals[j] != v) {
                    w_s3 = sample_states[j]; w_s4 = sample_states[i]; found_sep = true;
                }
            }
            pi_vals.push_back(v);
        }
        if (!found_coll || !found_sep) return r;

        fs::create_directories(cert_out_dir);

        // Attempt 1: Real Universal `(s : Int)` Semiconjugacy Proof directly over `evalProg` AST definitions!
        fs::path lp_univ = cert_out_dir / (r.cert_id + "_univ.lean");
        {
            std::ostringstream ls;
            ls << "-- FN-Exp4 Bare Lean 5-AST Universal Semiconjugacy Proof\n"
               << "namespace FNExp4SurrR2\n"
               << emit_lean_ast_interpreter_preamble()
               << emit_lean_prog_def(f_hat, "astFhat")
               << emit_lean_prog_def(o_hat, "astOhat")
               << emit_lean_prog_def(pi,    "astPi")
               << emit_lean_prog_def(f_bar, "astFbar")
               << emit_lean_prog_def(o_bar, "astObar")
               << "theorem universal_semiconjugacy (s : Int) :\n"
               << "    (do let y ← evalProg astFhat s; evalProg astPi y) =\n"
               << "    (do let q ← evalProg astPi s; evalProg astFbar q) ∧\n"
               << "    evalProg astOhat s =\n"
               << "    (do let q ← evalProg astPi s; evalProg astObar q) := by\n"
               << "  try simp +decide only [evalProg, evalNode, getNode?, astFhat, astOhat, astPi, astFbar, astObar,\n"
               << "    evalAlu2, euclidMod, List.getElem?_cons_zero, List.getElem?_cons_succ, Bind.bind, Option.bind,\n"
               << "    ite_true, ite_false, Int.reduceNeg, Int.toNat, Int.one_mul, Int.add_zero]\n"
               << "  try (repeat rw [mod_idem _ _ (by omega)])\n"
               << "  try (constructor <;> first | trivial | rfl | (congr 1; omega))\n\n"
               << "theorem witness_nontrivial :\n"
               << "    (" << w_s1 << " : Int) ≠ (" << w_s2 << " : Int) ∧\n"
               << "    evalProg astPi (" << w_s1 << ") = evalProg astPi (" << w_s2 << ") ∧\n"
               << "    evalProg astPi (" << w_s3 << ") ≠ evalProg astPi (" << w_s4 << ") := by decide\n"
               << "#print axioms universal_semiconjugacy\n"
               << "#print axioms witness_nontrivial\n"
               << "end FNExp4SurrR2\n";
            std::ofstream ofs(lp_univ, std::ios::trunc);
            ofs << ls.str();
        }
        auto uout = verify_bare_lean_file(lp_univ);
        if (uout.verdict == LeanVerdict::VerifiedTheorem) {
            r.level = Exp4EpistemicLevel::SurrogateProved_EmpiricalScopedVerified;
            r.lean_theorem_name = "FNExp4SurrR2.universal_semiconjugacy";
            r.lean_file_rel = lp_univ.filename().string();
            r.valid = true;
            r.hmac_hex = sign_receipt(r);
            return r;
        }

        // Attempt 2: Decidable Finite-Domain Semiconjugacy over ALL 5 ASTs (`FiniteConformanceVerified` ONLY!)
        fs::path lp_fin = cert_out_dir / (r.cert_id + "_finite.lean");
        {
            std::ostringstream ls;
            ls << "-- FN-Exp4 Bare Lean 5-AST Bounded-Domain Semiconjugacy Proof\n"
               << "namespace FNExp4SurrFin\n"
               << emit_lean_ast_interpreter_preamble()
               << emit_lean_prog_def(f_hat, "astFhat")
               << emit_lean_prog_def(o_hat, "astOhat")
               << emit_lean_prog_def(pi,    "astPi")
               << emit_lean_prog_def(f_bar, "astFbar")
               << emit_lean_prog_def(o_bar, "astObar")
               << "def domainSamples : List Int := [";
            for (size_t i = 0; i < sample_states.size(); ++i) ls << (i ? ", " : "") << "(" << sample_states[i] << ")";
            ls << "]\n"
               << "theorem finite_semiconjugacy_and_nontrivial :\n"
               << "    domainSamples.all (fun s =>\n"
               << "      ((do let y ← evalProg astFhat s; evalProg astPi y) ==\n"
               << "       (do let q ← evalProg astPi s; evalProg astFbar q)) &&\n"
               << "      (evalProg astOhat s ==\n"
               << "       (do let q ← evalProg astPi s; evalProg astObar q))) = true ∧\n"
               << "    (" << w_s1 << " : Int) ≠ (" << w_s2 << " : Int) ∧\n"
               << "    evalProg astPi (" << w_s1 << ") = evalProg astPi (" << w_s2 << ") ∧\n"
               << "    evalProg astPi (" << w_s3 << ") ≠ evalProg astPi (" << w_s4 << ") := by decide\n"
               << "#print axioms finite_semiconjugacy_and_nontrivial\n"
               << "end FNExp4SurrFin\n";
            std::ofstream ofs(lp_fin, std::ios::trunc);
            ofs << ls.str();
        }
        auto fout = verify_bare_lean_file(lp_fin);
        if (fout.verdict != LeanVerdict::VerifiedTheorem) {
            return r; // Fake/invalid quotient cleanly REJECTED by Bare Lean!
        }
        r.level = Exp4EpistemicLevel::FiniteConformanceVerified;
        r.lean_theorem_name = "FNExp4SurrFin.finite_semiconjugacy_and_nontrivial";
        r.lean_file_rel = lp_fin.filename().string();
        r.valid = true;
        r.hmac_hex = sign_receipt(r);
        return r;
    }

private:
    std::string sign_receipt(const AuthorityReceipt& r) const {
        std::ostringstream msg;
        msg << "FN_EXP4_AUTH_V2|" << r.cert_id << "|" << r.target_ast_sha256 << "|"
            << r.aux_ast_bundle_sha256 << "|" << r.spec_sha256 << "|"
            << r.domain_lo << "|" << r.domain_hi << "|" << r.max_ticks_bound << "|"
            << static_cast<int>(r.level) << "|" << r.lean_theorem_name << "|" << r.lean_file_rel;
        return hmac_sha256_hex(secret_, msg.str());
    }

    std::string secret_{};
    std::map<uint32_t, RefereeSpecEntry> specs_{};
};

} // namespace fn_exp4

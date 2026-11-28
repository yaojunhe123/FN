#pragma once

#include "bare_ast_vm.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace fn_exp {

class BitWriter {
public:
    void write_bit(uint32_t b) { bits_.push_back(static_cast<uint8_t>(b & 1u)); }

    void write_uint(uint64_t v, int width) {
        for (int i = width - 1; i >= 0; --i) {
            write_bit(static_cast<uint32_t>((v >> i) & 1ULL));
        }
    }

    void write_u64(uint64_t v) { write_uint(v, 64); }

    void write_elias_gamma(uint64_t v) {
        if (v == 0) throw std::invalid_argument("Elias-gamma requires v >= 1");
        int k = 0;
        while ((1ULL << (k + 1)) <= v && k < 62) ++k;
        for (int i = 0; i < k; ++i) write_bit(0u);
        write_bit(1u);
        write_uint(v - (1ULL << k), k);
    }

    void write_nat0(uint64_t v) { write_elias_gamma(v + 1ULL); }

    void write_signed_int(int64_t v) {
        if (v == 0) {
            write_bit(0u);
            return;
        }
        write_bit(1u);
        write_bit(v < 0 ? 1u : 0u);
        uint64_t mag = (v < 0) ? (static_cast<uint64_t>(-(v + 1)) + 1ULL) : static_cast<uint64_t>(v);
        write_elias_gamma(mag);
    }

    void write_string(const std::string& s) {
        write_nat0(s.size());
        for (unsigned char c : s) write_uint(c, 8);
    }

    void append_bits(const std::vector<uint8_t>& other) {
        bits_.insert(bits_.end(), other.begin(), other.end());
    }

    const std::vector<uint8_t>& bits() const noexcept { return bits_; }
    uint64_t bit_length() const noexcept { return static_cast<uint64_t>(bits_.size()); }

    std::vector<uint8_t> to_packed_bytes() const {
        std::vector<uint8_t> out(8 + (bits_.size() + 7) / 8, 0u);
        uint64_t blen = static_cast<uint64_t>(bits_.size());
        for (int i = 0; i < 8; ++i) out[i] = static_cast<uint8_t>((blen >> (i * 8)) & 0xFFu);
        for (size_t i = 0; i < bits_.size(); ++i) {
            if (bits_[i]) out[8 + i / 8] |= static_cast<uint8_t>(1u << (i % 8));
        }
        return out;
    }

private:
    std::vector<uint8_t> bits_;
};

class BitReader {
public:
    explicit BitReader(const std::vector<uint8_t>& bits) : bits_(bits) {}

    uint32_t read_bit() {
        if (pos_ >= bits_.size()) throw std::runtime_error("BitReader EOF");
        return bits_[pos_++];
    }

    uint64_t read_uint(int width) {
        uint64_t v = 0;
        for (int i = 0; i < width; ++i) v = (v << 1) | read_bit();
        return v;
    }

    uint64_t read_u64() { return read_uint(64); }

    uint64_t read_elias_gamma() {
        int k = 0;
        while (read_bit() == 0u) {
            if (++k > 63) throw std::runtime_error("Elias-gamma overflow");
        }
        uint64_t lo = read_uint(k);
        return (1ULL << k) + lo;
    }

    uint64_t read_nat0() {
        uint64_t m = read_elias_gamma();
        if (m == 0) throw std::runtime_error("Nat0 invalid zero");
        return m - 1ULL;
    }

    int64_t read_signed_int() {
        if (read_bit() == 0u) return 0;
        uint32_t neg = read_bit();
        uint64_t mag = read_elias_gamma();
        if (neg) {
            if (mag == static_cast<uint64_t>(std::numeric_limits<int64_t>::max()) + 1ULL) {
                return std::numeric_limits<int64_t>::min();
            }
            return -static_cast<int64_t>(mag);
        }
        return static_cast<int64_t>(mag);
    }

    std::string read_string() {
        uint64_t n = read_nat0();
        if (n > 1048576ULL) throw std::runtime_error("String length cap exceeded");
        std::string out;
        out.resize(static_cast<size_t>(n));
        for (size_t i = 0; i < static_cast<size_t>(n); ++i) {
            out[i] = static_cast<char>(static_cast<uint8_t>(read_uint(8)));
        }
        return out;
    }

    std::vector<uint8_t> remaining_bits() const {
        return std::vector<uint8_t>(bits_.begin() + static_cast<ptrdiff_t>(pos_), bits_.end());
    }

    bool at_end() const noexcept { return pos_ == bits_.size(); }
    size_t pos() const noexcept { return pos_; }

private:
    const std::vector<uint8_t>& bits_;
    size_t pos_{0};
};

// ============================================================================
// Pure-Data Rewrite Law
// ============================================================================
struct LearnedLaw {
    uint32_t    id{0};
    std::string name;
    bool        active{true};
    uint8_t     num_holes{0};
    AstProgram  guard_ast;
    AstProgram  pattern_ast;
    AstProgram  replacement_ast;
    uint32_t    birth_epoch{0};
    std::string birth_event_id;
    std::string origin{"synthesized"};
    std::string lean_theorem{"none"};
    uint64_t    code_bits{0};

    bool operator==(const LearnedLaw& o) const {
        return id == o.id && name == o.name && active == o.active && num_holes == o.num_holes &&
               guard_ast == o.guard_ast && pattern_ast == o.pattern_ast &&
               replacement_ast == o.replacement_ast && birth_epoch == o.birth_epoch &&
               birth_event_id == o.birth_event_id && origin == o.origin &&
               lean_theorem == o.lean_theorem && code_bits == o.code_bits;
    }
};

// ============================================================================
// Layer 7: Graph-Wired Evolvable Executable Learner Organ Network (All 4 Roles Active)
// ============================================================================
enum class LearnerOrganRole : uint8_t {
    DiagnosticFeatureExtractor = 0,
    CandidateScoringPolicy     = 1,
    SubtermGeneratorMacro      = 2,
    PruningFilter              = 3,
};

inline const char* learner_role_name(LearnerOrganRole r) noexcept {
    switch (r) {
        case LearnerOrganRole::DiagnosticFeatureExtractor: return "DiagnosticFeatureExtractor";
        case LearnerOrganRole::CandidateScoringPolicy: return "CandidateScoringPolicy";
        case LearnerOrganRole::SubtermGeneratorMacro: return "SubtermGeneratorMacro";
        case LearnerOrganRole::PruningFilter: return "PruningFilter";
    }
    return "Unknown";
}

struct LearnerOrgan {
    uint32_t         id{0};
    std::string      label;
    LearnerOrganRole role{LearnerOrganRole::DiagnosticFeatureExtractor};
    AstProgram       ast;
    LifecycleState   state{LifecycleState::Active};
    uint32_t         birth_epoch{0};
    std::string      birth_event_id;
    std::string      ast_sha256;

    bool operator==(const LearnerOrgan& o) const {
        return id == o.id && label == o.label && role == o.role && ast == o.ast &&
               state == o.state && birth_epoch == o.birth_epoch &&
               birth_event_id == o.birth_event_id && ast_sha256 == o.ast_sha256;
    }
};

struct LearnerTopologyEdge {
    uint32_t    from_organ_id{0};
    uint32_t    to_organ_id{0};
    std::string channel{"feature_to_score"};

    bool operator==(const LearnerTopologyEdge& o) const {
        return from_organ_id == o.from_organ_id && to_organ_id == o.to_organ_id &&
               channel == o.channel;
    }
};

struct DeterministicSearchState {
    uint64_t                 splitmix64_seed{0x9E3779B97F4A7C15ULL};
    uint64_t                 splitmix64_state{0x9E3779B97F4A7C15ULL};
    uint32_t                 enumerator_cursor{0};
    uint64_t                 evaluated_candidates{0};
    std::vector<std::string> explored_hashes;
    std::vector<std::string> pending_hashes;

    bool operator==(const DeterministicSearchState& o) const {
        return splitmix64_seed == o.splitmix64_seed && splitmix64_state == o.splitmix64_state &&
               enumerator_cursor == o.enumerator_cursor &&
               evaluated_candidates == o.evaluated_candidates &&
               explored_hashes == o.explored_hashes && pending_hashes == o.pending_hashes;
    }
};

struct LearnerMechanismState {
    // 1. Innate Fixed Constitutional Mechanisms (immutable)
    bool     innate_free_enumerator{true};
    bool     innate_checked_i128_vm{true};
    bool     innate_lean_verifier_gate{true};
    bool     innate_first_order_unifier{true};

    // 2. Open, Growable Graph-Wired Executable Learner Organs & Edges
    std::vector<LearnerOrgan>        learner_organs;
    std::vector<LearnerTopologyEdge> topology_edges;
    DeterministicSearchState         search_state{};

    // 3. Mutable Policy State & Production Priors
    uint8_t  stage_id{0};
    bool     bottleneck_guidance_enabled{false};
    std::array<uint16_t, 11> op_prior_weights{10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10};

    uint64_t active_organ_count() const noexcept {
        uint64_t c = 0;
        for (const auto& lo : learner_organs) {
            if (lo.state == LifecycleState::Active) ++c;
        }
        return c;
    }

    uint64_t topology_signature() const noexcept {
        uint64_t sig = static_cast<uint64_t>(stage_id) |
                       (bottleneck_guidance_enabled ? 16ULL : 0ULL) |
                       (learner_organs.size() << 8) |
                       (topology_edges.size() << 20);
        return sig;
    }

    bool operator==(const LearnerMechanismState& o) const {
        return innate_free_enumerator == o.innate_free_enumerator &&
               innate_checked_i128_vm == o.innate_checked_i128_vm &&
               innate_lean_verifier_gate == o.innate_lean_verifier_gate &&
               innate_first_order_unifier == o.innate_first_order_unifier &&
               learner_organs == o.learner_organs &&
               topology_edges == o.topology_edges &&
               search_state == o.search_state &&
               stage_id == o.stage_id &&
               bottleneck_guidance_enabled == o.bottleneck_guidance_enabled &&
               op_prior_weights == o.op_prior_weights;
    }
};

// ============================================================================
// White-Box Algebraic, Quotient, Counterexample, Provenance, Budget, & NegTransfer Records
// ============================================================================
struct AlgebraicObjectRecord {
    std::string id;
    std::string kind;
    uint32_t    dimension{0};
    uint32_t    mul_ops_per_step{0};
    std::string status;
    std::string domain_guard;
    std::string discovered_at_event;
    std::string notes;

    bool operator==(const AlgebraicObjectRecord& o) const {
        return id == o.id && kind == o.kind && dimension == o.dimension &&
               mul_ops_per_step == o.mul_ops_per_step && status == o.status &&
               domain_guard == o.domain_guard && discovered_at_event == o.discovered_at_event &&
               notes == o.notes;
    }
};

struct QuotientSpaceRecord {
    std::string id;
    std::string equivalence_relation;
    std::string quotient_space;
    uint32_t    num_classes{0};
    std::string discovered_at_event;

    bool operator==(const QuotientSpaceRecord& o) const {
        return id == o.id && equivalence_relation == o.equivalence_relation &&
               quotient_space == o.quotient_space && num_classes == o.num_classes &&
               discovered_at_event == o.discovered_at_event;
    }
};

struct CounterexampleRecord {
    std::string event_id;
    std::string target_id;
    std::string predicate_tested;
    std::string witness_inputs;
    std::string reason;

    bool operator==(const CounterexampleRecord& o) const {
        return event_id == o.event_id && target_id == o.target_id &&
               predicate_tested == o.predicate_tested && witness_inputs == o.witness_inputs &&
               reason == o.reason;
    }
};

struct ProvenanceRecord {
    std::string artifact_kind;
    uint32_t    artifact_id{0};
    std::string origin;
    std::string source_event_id;
    std::string parent_refs;

    bool operator==(const ProvenanceRecord& o) const {
        return artifact_kind == o.artifact_kind && artifact_id == o.artifact_id &&
               origin == o.origin && source_event_id == o.source_event_id &&
               parent_refs == o.parent_refs;
    }
};

struct BudgetLedgerEntry {
    uint32_t    seq_no{0};
    std::string event_id;
    uint32_t    epoch{0};
    std::string stage_name;
    uint64_t    candidates_evaluated{0};
    uint64_t    vm_ticks_spent{0};
    uint32_t    lean_checks_run{0};
    uint64_t    mdl_active_before{0};
    uint64_t    mdl_active_after{0};

    bool operator==(const BudgetLedgerEntry& o) const {
        return seq_no == o.seq_no && event_id == o.event_id && epoch == o.epoch &&
               stage_name == o.stage_name && candidates_evaluated == o.candidates_evaluated &&
               vm_ticks_spent == o.vm_ticks_spent && lean_checks_run == o.lean_checks_run &&
               mdl_active_before == o.mdl_active_before && mdl_active_after == o.mdl_active_after;
    }
};

struct NegativeTransferEntry {
    std::string event_id;
    uint32_t    epoch{0};
    std::string candidate_id;
    std::string probe_id;
    int64_t     expected_value{0};
    int64_t     observed_value{0};
    uint64_t    ticks_before{0};
    uint64_t    ticks_after{0};
    std::string action_taken;

    bool operator==(const NegativeTransferEntry& o) const {
        return event_id == o.event_id && epoch == o.epoch && candidate_id == o.candidate_id &&
               probe_id == o.probe_id && expected_value == o.expected_value &&
               observed_value == o.observed_value && ticks_before == o.ticks_before &&
               ticks_after == o.ticks_after && action_taken == o.action_taken;
    }
};

struct OrganomeState {
    std::string                        constitution_sha256;
    std::vector<OrganPayload>          organs;              // Layer 2: Write-Once Immutable
    std::vector<ProofCertRecord>       proof_certs;         // Layer 3: Write-Once Append-Only
    std::vector<LineageEdge>           lineage;             // Layer 4: Append-Only
    std::vector<ActiveStatusEntry>     status_index;        // Layer 5: Versioned CoW Index
    std::vector<TaskRouteEntry>        routing_table;       // Layer 6: Atomic Task Routing Table
    std::vector<LearnedLaw>            laws;                // Pure-data rewrite laws
    LearnerMechanismState              learner;             // Layer 7: Graph-Wired Evolvable Learner

    std::vector<AlgebraicObjectRecord> algebras;
    std::vector<QuotientSpaceRecord>   quotients;
    std::vector<CounterexampleRecord>  counterexamples;
    std::vector<ProvenanceRecord>      provenance;
    std::vector<BudgetLedgerEntry>     budget_ledger;
    std::vector<NegativeTransferEntry> negative_transfers;

    uint32_t    epoch{0};
    std::string stage_name{"S00_initial"};
    uint64_t    rng_state{0x9E3779B97F4A7C15ULL};

    const ActiveStatusEntry* find_status(uint32_t oid) const noexcept {
        for (const auto& s : status_index) {
            if (s.organ_id == oid) return &s;
        }
        return nullptr;
    }
    ActiveStatusEntry* find_status_mut(uint32_t oid) noexcept {
        for (auto& s : status_index) {
            if (s.organ_id == oid) return &s;
        }
        return nullptr;
    }
};

inline bool strict_equals(const OrganomeState& a, const OrganomeState& b) {
    return a.constitution_sha256 == b.constitution_sha256 &&
           a.organs == b.organs &&
           a.proof_certs == b.proof_certs &&
           a.lineage == b.lineage &&
           a.status_index == b.status_index &&
           a.routing_table == b.routing_table &&
           a.laws == b.laws &&
           a.learner == b.learner &&
           a.algebras == b.algebras &&
           a.quotients == b.quotients &&
           a.counterexamples == b.counterexamples &&
           a.provenance == b.provenance &&
           a.budget_ledger == b.budget_ledger &&
           a.negative_transfers == b.negative_transfers &&
           a.epoch == b.epoch &&
           a.stage_name == b.stage_name &&
           a.rng_state == b.rng_state;
}

// Canonical task-routed VM evaluator enforcing Active L5 status, sparse ID lookup,
// valid canonical ProofCertRecord binding, input domain bounds, and resource budget cap.
inline EvalResult evaluate_routed_task(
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
    uint64_t effective_budget = std::min(tick_budget, bind.resource_tick_bound);
    return evaluate_program(target_org->ast, params, num_params, arr, n, &st.organs, effective_budget, check_variant);
}

// ============================================================================
// Graph-Wired Deterministic SplitMix64 Bounded Search across ALL 4 LearnerOrgan Roles
// ============================================================================
inline uint64_t splitmix64_next(uint64_t& state) noexcept {
    state += 0x9E3779B97F4A7C15ULL;
    uint64_t z = state;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

struct DeterministicSearchProbeOutcome {
    uint64_t                 start_seed{0};
    uint64_t                 end_rng_state{0};
    int64_t                  extracted_feature{0};
    uint32_t                 wired_edges_traversed{0};
    uint32_t                 macros_applied{0};
    uint32_t                 candidates_ranked{0};
    uint32_t                 candidates_pruned{0};
    int64_t                  top_candidate_score{0};
    std::string              top_candidate_ast_sha256;
    std::vector<std::string> candidate_hashes;
    uint64_t                 total_vm_ticks{0};
};

inline AstProgram substitute_hole_0(const AstProgram& tmpl, const AstProgram& sub) {
    // Splice `sub`'s AST nodes into `tmpl`, replacing any pattern-hole Var node (kPatternHoleBase)
    AstProgram out;
    out.param_argc = std::max(tmpl.param_argc, sub.param_argc);
    out.return_arity = tmpl.return_arity;
    std::vector<int32_t> tmap(tmpl.nodes.size(), -1);
    for (size_t i = 0; i < tmpl.nodes.size(); ++i) {
        const auto& nd = tmpl.nodes[i];
        if (nd.op == AstOp::Var && nd.aux >= kPatternHoleBase) {
            std::vector<int32_t> smap(sub.nodes.size(), -1);
            for (size_t j = 0; j < sub.nodes.size(); ++j) {
                AstNode cp = sub.nodes[j];
                for (int c = 0; c < 4; ++c) {
                    if (cp.ch[c] >= 0) cp.ch[c] = smap[static_cast<size_t>(cp.ch[c])];
                }
                smap[j] = out.add(cp);
            }
            tmap[i] = smap[static_cast<size_t>(sub.root)];
        } else {
            AstNode cp = nd;
            for (int c = 0; c < 4; ++c) {
                if (cp.ch[c] >= 0) cp.ch[c] = tmap[static_cast<size_t>(cp.ch[c])];
            }
            tmap[i] = out.add(cp);
        }
    }
    out.root = (tmpl.root >= 0) ? tmap[static_cast<size_t>(tmpl.root)] : -1;
    return out;
}

inline DeterministicSearchProbeOutcome run_deterministic_learner_search_probe(
    const LearnerMechanismState& learner,
    uint64_t seed,
    const std::vector<int64_t>& trace,
    uint32_t num_candidates = 12) {
    DeterministicSearchProbeOutcome out;
    out.start_seed = seed;
    uint64_t rng = seed;

    // 1. Evaluate all active DiagnosticFeatureExtractor organs
    std::map<uint32_t, const LearnerOrgan*> by_id;
    std::map<uint32_t, int64_t> extractor_outputs;
    for (const auto& lo : learner.learner_organs) {
        if (lo.state != LifecycleState::Active) continue;
        by_id[lo.id] = &lo;
        if (lo.role == LearnerOrganRole::DiagnosticFeatureExtractor) {
            int64_t ps[4]{static_cast<int64_t>(trace.size()), 0, 0, 0};
            auto r = evaluate_program(lo.ast, ps, lo.ast.param_argc,
                                      trace.empty() ? nullptr : trace.data(),
                                      static_cast<int32_t>(trace.size()), nullptr);
            out.total_vm_ticks += r.vm_ticks;
            int64_t fv = (r.status == ExecStatus::Ok) ? r.scalar_i64() : 0;
            extractor_outputs[lo.id] = fv;
            out.extracted_feature += fv;
        }
    }

    // 2. Propagate extracted signals strictly over active LearnerTopologyEdges!
    // Downstream organs receive ZERO signal unless a live edge wires them to an active extractor!
    std::map<uint32_t, int64_t> wired_input_for;
    std::set<uint32_t> has_live_input;
    for (const auto& edge : learner.topology_edges) {
        auto it_src = by_id.find(edge.from_organ_id);
        auto it_dst = by_id.find(edge.to_organ_id);
        if (it_src == by_id.end() || it_dst == by_id.end()) continue;
        auto it_f = extractor_outputs.find(edge.from_organ_id);
        if (it_f != extractor_outputs.end()) {
            wired_input_for[edge.to_organ_id] += it_f->second;
            has_live_input.insert(edge.to_organ_id);
            ++out.wired_edges_traversed;
        }
    }

    // Identify first active Macro, Filter, and Scorer organs wired cleanly via topology_edges
    const LearnerOrgan* wired_macro = nullptr;
    const LearnerOrgan* wired_filter = nullptr;
    const LearnerOrgan* active_scorer = nullptr;
    int64_t scorer_wired_feat = 0;
    int64_t filter_wired_feat = 0;
    for (const auto& lo : learner.learner_organs) {
        if (lo.state != LifecycleState::Active) continue;
        if (lo.role == LearnerOrganRole::SubtermGeneratorMacro && !wired_macro && has_live_input.count(lo.id)) {
            wired_macro = &lo;
        } else if (lo.role == LearnerOrganRole::PruningFilter && !wired_filter && has_live_input.count(lo.id)) {
            wired_filter = &lo;
            filter_wired_feat = wired_input_for[lo.id];
        } else if (lo.role == LearnerOrganRole::CandidateScoringPolicy && !active_scorer) {
            active_scorer = &lo;
            scorer_wired_feat = has_live_input.count(lo.id) ? wired_input_for[lo.id] : 0;
        }
    }

    int64_t best_score = std::numeric_limits<int64_t>::min();
    for (uint32_t i = 0; i < num_candidates; ++i) {
        uint64_t rbits = splitmix64_next(rng);
        AluOp aop = static_cast<AluOp>((rbits % 4u)); // +, -, *, /
        int64_t cval = static_cast<int64_t>((rbits >> 8) % 5u) + 1;
        AstProgram base;
        base.param_argc = 1;
        base.return_arity = 1;
        int32_t vp = base.add({AstOp::Var, 0, -1, 0, {-1, -1, -1, -1}});
        int32_t lc = base.add({AstOp::Lit, 0, -1, cval, {-1, -1, -1, -1}});
        base.root = base.add({AstOp::Alu2, static_cast<uint8_t>(aop), -1, 0, {vp, lc, -1, -1}});

        // Execute wired SubtermGeneratorMacro if edge connected
        AstProgram cand = base;
        if (wired_macro) {
            cand = substitute_hole_0(wired_macro->ast, base);
            ++out.macros_applied;
        }
        std::string h = compute_ast_sha256(cand);
        out.candidate_hashes.push_back(h);

        // Execute wired PruningFilter (returns 0 -> prune candidate!)
        if (wired_filter) {
            int64_t fp[4]{filter_wired_feat, static_cast<int64_t>(aop), cval, static_cast<int64_t>(cand.nodes.size())};
            auto fr = evaluate_program(wired_filter->ast, fp, wired_filter->ast.param_argc, nullptr, 0, nullptr);
            out.total_vm_ticks += fr.vm_ticks;
            if (fr.status == ExecStatus::Ok && fr.scalar_i64() == 0) {
                ++out.candidates_pruned;
                continue;
            }
        }

        // Execute CandidateScoringPolicy driven strictly by `scorer_wired_feat` from incoming edges
        int64_t score = static_cast<int64_t>(learner.op_prior_weights[static_cast<size_t>(AstOp::Alu2)]);
        if (active_scorer) {
            int64_t sp[4]{scorer_wired_feat, static_cast<int64_t>(aop), cval, static_cast<int64_t>(cand.nodes.size())};
            auto sr = evaluate_program(active_scorer->ast, sp, active_scorer->ast.param_argc, nullptr, 0, nullptr);
            out.total_vm_ticks += sr.vm_ticks;
            if (sr.status == ExecStatus::Ok) score += sr.scalar_i64();
        } else {
            score -= static_cast<int64_t>(cand.nodes.size()) * 2;
        }
        ++out.candidates_ranked;
        if (score > best_score) {
            best_score = score;
            out.top_candidate_ast_sha256 = h;
        }
    }
    out.top_candidate_score = (out.candidates_ranked > 0) ? best_score : 0;
    out.end_rng_state = rng;
    return out;
}

// ============================================================================
// AST + Full 1-to-1 Prefix-Free Kraft Codec
// ============================================================================
inline void encode_ast_node(BitWriter& w, const AstNode& nd) {
    w.write_uint(static_cast<uint64_t>(nd.op) & 0x0Fu, 4);
    w.write_uint(nd.aux & 0xFFu, 8);
    w.write_signed_int(nd.organ_id);
    w.write_signed_int(nd.lit_val);
    for (int i = 0; i < 4; ++i) w.write_signed_int(nd.ch[i]);
}

inline AstNode decode_ast_node(BitReader& r) {
    AstNode nd;
    uint64_t op_v = r.read_uint(4);
    if (op_v > 10) throw std::runtime_error("Invalid AST opcode");
    nd.op = static_cast<AstOp>(op_v);
    nd.aux = static_cast<uint8_t>(r.read_uint(8));
    nd.organ_id = static_cast<int32_t>(r.read_signed_int());
    nd.lit_val = r.read_signed_int();
    for (int i = 0; i < 4; ++i) nd.ch[i] = static_cast<int32_t>(r.read_signed_int());
    return nd;
}

inline void encode_ast_program(BitWriter& w, const AstProgram& p) {
    w.write_nat0(p.nodes.size());
    for (const auto& nd : p.nodes) encode_ast_node(w, nd);
    w.write_signed_int(p.root);
    w.write_uint(p.param_argc & 0x0Fu, 4);
    w.write_uint(p.return_arity & 0x07u, 3);
}

inline AstProgram decode_ast_program(BitReader& r) {
    AstProgram p;
    uint64_t n = r.read_nat0();
    p.nodes.resize(static_cast<size_t>(n));
    for (size_t i = 0; i < static_cast<size_t>(n); ++i) p.nodes[i] = decode_ast_node(r);
    p.root = static_cast<int32_t>(r.read_signed_int());
    p.param_argc = static_cast<uint8_t>(r.read_uint(4));
    p.return_arity = static_cast<uint8_t>(r.read_uint(3));
    return p;
}

inline uint64_t ast_bit_length(const AstProgram& p) {
    BitWriter w;
    encode_ast_program(w, p);
    return w.bit_length();
}

inline void encode_learner_state(BitWriter& w, const LearnerMechanismState& lr) {
    w.write_uint(lr.innate_free_enumerator ? 1u : 0u, 1);
    w.write_uint(lr.innate_checked_i128_vm ? 1u : 0u, 1);
    w.write_uint(lr.innate_lean_verifier_gate ? 1u : 0u, 1);
    w.write_uint(lr.innate_first_order_unifier ? 1u : 0u, 1);

    w.write_nat0(lr.learner_organs.size());
    for (const auto& lo : lr.learner_organs) {
        w.write_nat0(lo.id);
        w.write_string(lo.label);
        w.write_uint(static_cast<uint64_t>(lo.role) & 0x03u, 2);
        encode_ast_program(w, lo.ast);
        w.write_uint(static_cast<uint64_t>(lo.state) & 0x03u, 2);
        w.write_nat0(lo.birth_epoch);
        w.write_string(lo.birth_event_id);
        w.write_string(lo.ast_sha256);
    }

    w.write_nat0(lr.topology_edges.size());
    for (const auto& e : lr.topology_edges) {
        w.write_nat0(e.from_organ_id);
        w.write_nat0(e.to_organ_id);
        w.write_string(e.channel);
    }

    w.write_u64(lr.search_state.splitmix64_seed);
    w.write_u64(lr.search_state.splitmix64_state);
    w.write_nat0(lr.search_state.enumerator_cursor);
    w.write_u64(lr.search_state.evaluated_candidates);
    w.write_nat0(lr.search_state.explored_hashes.size());
    for (const auto& h : lr.search_state.explored_hashes) w.write_string(h);
    w.write_nat0(lr.search_state.pending_hashes.size());
    for (const auto& h : lr.search_state.pending_hashes) w.write_string(h);

    w.write_uint(lr.stage_id & 0x0Fu, 4);
    w.write_uint(lr.bottleneck_guidance_enabled ? 1u : 0u, 1);
    for (uint16_t wt : lr.op_prior_weights) w.write_uint(wt & 0x3FFu, 10);
}

inline LearnerMechanismState decode_learner_state(BitReader& r) {
    LearnerMechanismState lr;
    lr.innate_free_enumerator = (r.read_uint(1) == 1u);
    lr.innate_checked_i128_vm = (r.read_uint(1) == 1u);
    lr.innate_lean_verifier_gate = (r.read_uint(1) == 1u);
    lr.innate_first_order_unifier = (r.read_uint(1) == 1u);

    uint64_t nlo = r.read_nat0();
    lr.learner_organs.resize(static_cast<size_t>(nlo));
    for (size_t i = 0; i < static_cast<size_t>(nlo); ++i) {
        LearnerOrgan lo;
        lo.id = static_cast<uint32_t>(r.read_nat0());
        lo.label = r.read_string();
        lo.role = static_cast<LearnerOrganRole>(r.read_uint(2));
        lo.ast = decode_ast_program(r);
        lo.state = static_cast<LifecycleState>(r.read_uint(2));
        lo.birth_epoch = static_cast<uint32_t>(r.read_nat0());
        lo.birth_event_id = r.read_string();
        lo.ast_sha256 = r.read_string();
        lr.learner_organs[i] = std::move(lo);
    }

    uint64_t nle = r.read_nat0();
    lr.topology_edges.resize(static_cast<size_t>(nle));
    for (size_t i = 0; i < static_cast<size_t>(nle); ++i) {
        lr.topology_edges[i].from_organ_id = static_cast<uint32_t>(r.read_nat0());
        lr.topology_edges[i].to_organ_id = static_cast<uint32_t>(r.read_nat0());
        lr.topology_edges[i].channel = r.read_string();
    }

    lr.search_state.splitmix64_seed = r.read_u64();
    lr.search_state.splitmix64_state = r.read_u64();
    lr.search_state.enumerator_cursor = static_cast<uint32_t>(r.read_nat0());
    lr.search_state.evaluated_candidates = r.read_u64();
    uint64_t neh = r.read_nat0();
    lr.search_state.explored_hashes.resize(static_cast<size_t>(neh));
    for (size_t i = 0; i < static_cast<size_t>(neh); ++i) lr.search_state.explored_hashes[i] = r.read_string();
    uint64_t nph = r.read_nat0();
    lr.search_state.pending_hashes.resize(static_cast<size_t>(nph));
    for (size_t i = 0; i < static_cast<size_t>(nph); ++i) lr.search_state.pending_hashes[i] = r.read_string();

    lr.stage_id = static_cast<uint8_t>(r.read_uint(4));
    lr.bottleneck_guidance_enabled = (r.read_uint(1) == 1u);
    for (uint16_t& wt : lr.op_prior_weights) wt = static_cast<uint16_t>(r.read_uint(10));
    return lr;
}

inline void encode_full_organome(BitWriter& w, const OrganomeState& st) {
    // 0. Header / Constitution / Deterministic Seed
    w.write_string(st.constitution_sha256);
    w.write_nat0(st.epoch);
    w.write_string(st.stage_name);
    w.write_u64(st.rng_state);

    // 1. Layer 2: Write-Once Organ Payloads
    w.write_nat0(st.organs.size());
    for (const auto& o : st.organs) {
        w.write_nat0(o.id);
        w.write_string(o.name);
        encode_ast_program(w, o.ast);
        w.write_nat0(o.birth_epoch);
        w.write_string(o.birth_stage);
        w.write_string(o.birth_event_id);
        w.write_string(o.origin);
        w.write_string(o.ast_sha256);
        w.write_string(o.payload_sha256);
        w.write_u64(o.code_bits);
    }

    // 2. Layer 3: Proof Certificates
    w.write_nat0(st.proof_certs.size());
    for (const auto& c : st.proof_certs) {
        w.write_string(c.cert_id);
        w.write_string(c.subject_type);
        w.write_nat0(c.subject_id);
        w.write_string(c.ast_sha256);
        w.write_uint(c.semantic_cert ? 1u : 0u, 1);
        w.write_uint(c.safety_cert ? 1u : 0u, 1);
        w.write_uint(c.termination_cert ? 1u : 0u, 1);
        w.write_uint(c.resource_cert ? 1u : 0u, 1);
        w.write_u64(c.resource_tick_bound);
        w.write_string(c.domain_guard);
        w.write_string(c.lean_theorem);
        w.write_uint(c.lean_verified ? 1u : 0u, 1);
        w.write_uint(c.cpp_diff_verified ? 1u : 0u, 1);
        w.write_nat0(c.issued_epoch);
        w.write_string(c.cert_sha256);
    }

    // 3. Layer 4: Append-Only Lineage Edges
    w.write_nat0(st.lineage.size());
    for (const auto& le : st.lineage) {
        w.write_nat0(le.seq_no);
        w.write_string(le.event_id);
        w.write_signed_int(le.parent_organ_id);
        w.write_signed_int(le.child_organ_id);
        w.write_string(le.relation);
        w.write_nat0(le.epoch);
    }

    // 4. Layer 5: Versioned CoW Active Status Index
    w.write_nat0(st.status_index.size());
    for (const auto& s : st.status_index) {
        w.write_nat0(s.organ_id);
        w.write_uint(static_cast<uint64_t>(s.state) & 0x03u, 2);
        w.write_signed_int(s.superseded_by);
        w.write_nat0(s.updated_epoch);
        w.write_string(s.updated_by_event_id);
    }

    // 5. Layer 6: Atomic Task Routing Table
    w.write_nat0(st.routing_table.size());
    for (const auto& rt : st.routing_table) {
        w.write_nat0(rt.task_idx);
        w.write_string(rt.task_name);
        w.write_signed_int(rt.active_organ_id);
        w.write_signed_int(rt.fallback_organ_id);
        w.write_nat0(rt.updated_epoch);
        w.write_string(rt.updated_by_event_id);
    }

    // 6. Pure-Data Rewrite Laws
    w.write_nat0(st.laws.size());
    for (const auto& l : st.laws) {
        w.write_nat0(l.id);
        w.write_string(l.name);
        w.write_uint(l.active ? 1u : 0u, 1);
        w.write_uint(l.num_holes & 0x0Fu, 4);
        encode_ast_program(w, l.guard_ast);
        encode_ast_program(w, l.pattern_ast);
        encode_ast_program(w, l.replacement_ast);
        w.write_nat0(l.birth_epoch);
        w.write_string(l.birth_event_id);
        w.write_string(l.origin);
        w.write_string(l.lean_theorem);
        w.write_u64(l.code_bits);
    }

    // 7. Layer 7: Graph-Wired Evolvable Learner Organ Network
    encode_learner_state(w, st.learner);

    // 8. Mathematical Algebraic Objects
    w.write_nat0(st.algebras.size());
    for (const auto& a : st.algebras) {
        w.write_string(a.id);
        w.write_string(a.kind);
        w.write_nat0(a.dimension);
        w.write_nat0(a.mul_ops_per_step);
        w.write_string(a.status);
        w.write_string(a.domain_guard);
        w.write_string(a.discovered_at_event);
        w.write_string(a.notes);
    }

    // 9. Quotient Spaces
    w.write_nat0(st.quotients.size());
    for (const auto& q : st.quotients) {
        w.write_string(q.id);
        w.write_string(q.equivalence_relation);
        w.write_string(q.quotient_space);
        w.write_nat0(q.num_classes);
        w.write_string(q.discovered_at_event);
    }

    // 10. Counterexamples History
    w.write_nat0(st.counterexamples.size());
    for (const auto& ce : st.counterexamples) {
        w.write_string(ce.event_id);
        w.write_string(ce.target_id);
        w.write_string(ce.predicate_tested);
        w.write_string(ce.witness_inputs);
        w.write_string(ce.reason);
    }

    // 11. Provenance History
    w.write_nat0(st.provenance.size());
    for (const auto& pr : st.provenance) {
        w.write_string(pr.artifact_kind);
        w.write_nat0(pr.artifact_id);
        w.write_string(pr.origin);
        w.write_string(pr.source_event_id);
        w.write_string(pr.parent_refs);
    }

    // 12. Budget Trace Ledger
    w.write_nat0(st.budget_ledger.size());
    for (const auto& bl : st.budget_ledger) {
        w.write_nat0(bl.seq_no);
        w.write_string(bl.event_id);
        w.write_nat0(bl.epoch);
        w.write_string(bl.stage_name);
        w.write_u64(bl.candidates_evaluated);
        w.write_u64(bl.vm_ticks_spent);
        w.write_nat0(bl.lean_checks_run);
        w.write_u64(bl.mdl_active_before);
        w.write_u64(bl.mdl_active_after);
    }

    // 13. Negative Transfer Records
    w.write_nat0(st.negative_transfers.size());
    for (const auto& nt : st.negative_transfers) {
        w.write_string(nt.event_id);
        w.write_nat0(nt.epoch);
        w.write_string(nt.candidate_id);
        w.write_string(nt.probe_id);
        w.write_signed_int(nt.expected_value);
        w.write_signed_int(nt.observed_value);
        w.write_u64(nt.ticks_before);
        w.write_u64(nt.ticks_after);
        w.write_string(nt.action_taken);
    }
}

inline OrganomeState decode_full_organome(BitReader& r) {
    OrganomeState st;
    st.constitution_sha256 = r.read_string();
    st.epoch = static_cast<uint32_t>(r.read_nat0());
    st.stage_name = r.read_string();
    st.rng_state = r.read_u64();

    uint64_t no = r.read_nat0();
    st.organs.resize(static_cast<size_t>(no));
    for (size_t i = 0; i < static_cast<size_t>(no); ++i) {
        OrganPayload o;
        o.id = static_cast<uint32_t>(r.read_nat0());
        o.name = r.read_string();
        o.ast = decode_ast_program(r);
        o.birth_epoch = static_cast<uint32_t>(r.read_nat0());
        o.birth_stage = r.read_string();
        o.birth_event_id = r.read_string();
        o.origin = r.read_string();
        o.ast_sha256 = r.read_string();
        o.payload_sha256 = r.read_string();
        o.code_bits = r.read_u64();
        st.organs[i] = std::move(o);
    }

    uint64_t nc = r.read_nat0();
    st.proof_certs.resize(static_cast<size_t>(nc));
    for (size_t i = 0; i < static_cast<size_t>(nc); ++i) {
        ProofCertRecord c;
        c.cert_id = r.read_string();
        c.subject_type = r.read_string();
        c.subject_id = static_cast<uint32_t>(r.read_nat0());
        c.ast_sha256 = r.read_string();
        c.semantic_cert = (r.read_uint(1) == 1u);
        c.safety_cert = (r.read_uint(1) == 1u);
        c.termination_cert = (r.read_uint(1) == 1u);
        c.resource_cert = (r.read_uint(1) == 1u);
        c.resource_tick_bound = r.read_u64();
        c.domain_guard = r.read_string();
        c.lean_theorem = r.read_string();
        c.lean_verified = (r.read_uint(1) == 1u);
        c.cpp_diff_verified = (r.read_uint(1) == 1u);
        c.issued_epoch = static_cast<uint32_t>(r.read_nat0());
        c.cert_sha256 = r.read_string();
        st.proof_certs[i] = std::move(c);
    }

    uint64_t nl_edge = r.read_nat0();
    st.lineage.resize(static_cast<size_t>(nl_edge));
    for (size_t i = 0; i < static_cast<size_t>(nl_edge); ++i) {
        LineageEdge le;
        le.seq_no = static_cast<uint32_t>(r.read_nat0());
        le.event_id = r.read_string();
        le.parent_organ_id = static_cast<int32_t>(r.read_signed_int());
        le.child_organ_id = static_cast<int32_t>(r.read_signed_int());
        le.relation = r.read_string();
        le.epoch = static_cast<uint32_t>(r.read_nat0());
        st.lineage[i] = std::move(le);
    }

    uint64_t ns = r.read_nat0();
    st.status_index.resize(static_cast<size_t>(ns));
    for (size_t i = 0; i < static_cast<size_t>(ns); ++i) {
        ActiveStatusEntry se;
        se.organ_id = static_cast<uint32_t>(r.read_nat0());
        se.state = static_cast<LifecycleState>(r.read_uint(2));
        se.superseded_by = static_cast<int32_t>(r.read_signed_int());
        se.updated_epoch = static_cast<uint32_t>(r.read_nat0());
        se.updated_by_event_id = r.read_string();
        st.status_index[i] = std::move(se);
    }

    uint64_t nr = r.read_nat0();
    st.routing_table.resize(static_cast<size_t>(nr));
    for (size_t i = 0; i < static_cast<size_t>(nr); ++i) {
        TaskRouteEntry rt;
        rt.task_idx = static_cast<uint32_t>(r.read_nat0());
        rt.task_name = r.read_string();
        rt.active_organ_id = static_cast<int32_t>(r.read_signed_int());
        rt.fallback_organ_id = static_cast<int32_t>(r.read_signed_int());
        rt.updated_epoch = static_cast<uint32_t>(r.read_nat0());
        rt.updated_by_event_id = r.read_string();
        st.routing_table[i] = std::move(rt);
    }

    uint64_t nl = r.read_nat0();
    st.laws.resize(static_cast<size_t>(nl));
    for (size_t i = 0; i < static_cast<size_t>(nl); ++i) {
        LearnedLaw l;
        l.id = static_cast<uint32_t>(r.read_nat0());
        l.name = r.read_string();
        l.active = (r.read_uint(1) == 1u);
        l.num_holes = static_cast<uint8_t>(r.read_uint(4));
        l.guard_ast = decode_ast_program(r);
        l.pattern_ast = decode_ast_program(r);
        l.replacement_ast = decode_ast_program(r);
        l.birth_epoch = static_cast<uint32_t>(r.read_nat0());
        l.birth_event_id = r.read_string();
        l.origin = r.read_string();
        l.lean_theorem = r.read_string();
        l.code_bits = r.read_u64();
        st.laws[i] = std::move(l);
    }

    st.learner = decode_learner_state(r);

    uint64_t na = r.read_nat0();
    st.algebras.resize(static_cast<size_t>(na));
    for (size_t i = 0; i < static_cast<size_t>(na); ++i) {
        AlgebraicObjectRecord a;
        a.id = r.read_string();
        a.kind = r.read_string();
        a.dimension = static_cast<uint32_t>(r.read_nat0());
        a.mul_ops_per_step = static_cast<uint32_t>(r.read_nat0());
        a.status = r.read_string();
        a.domain_guard = r.read_string();
        a.discovered_at_event = r.read_string();
        a.notes = r.read_string();
        st.algebras[i] = std::move(a);
    }

    uint64_t nq = r.read_nat0();
    st.quotients.resize(static_cast<size_t>(nq));
    for (size_t i = 0; i < static_cast<size_t>(nq); ++i) {
        QuotientSpaceRecord q;
        q.id = r.read_string();
        q.equivalence_relation = r.read_string();
        q.quotient_space = r.read_string();
        q.num_classes = static_cast<uint32_t>(r.read_nat0());
        q.discovered_at_event = r.read_string();
        st.quotients[i] = std::move(q);
    }

    uint64_t nce = r.read_nat0();
    st.counterexamples.resize(static_cast<size_t>(nce));
    for (size_t i = 0; i < static_cast<size_t>(nce); ++i) {
        CounterexampleRecord ce;
        ce.event_id = r.read_string();
        ce.target_id = r.read_string();
        ce.predicate_tested = r.read_string();
        ce.witness_inputs = r.read_string();
        ce.reason = r.read_string();
        st.counterexamples[i] = std::move(ce);
    }

    uint64_t np = r.read_nat0();
    st.provenance.resize(static_cast<size_t>(np));
    for (size_t i = 0; i < static_cast<size_t>(np); ++i) {
        ProvenanceRecord pr;
        pr.artifact_kind = r.read_string();
        pr.artifact_id = static_cast<uint32_t>(r.read_nat0());
        pr.origin = r.read_string();
        pr.source_event_id = r.read_string();
        pr.parent_refs = r.read_string();
        st.provenance[i] = std::move(pr);
    }

    uint64_t nbl = r.read_nat0();
    st.budget_ledger.resize(static_cast<size_t>(nbl));
    for (size_t i = 0; i < static_cast<size_t>(nbl); ++i) {
        BudgetLedgerEntry bl;
        bl.seq_no = static_cast<uint32_t>(r.read_nat0());
        bl.event_id = r.read_string();
        bl.epoch = static_cast<uint32_t>(r.read_nat0());
        bl.stage_name = r.read_string();
        bl.candidates_evaluated = r.read_u64();
        bl.vm_ticks_spent = r.read_u64();
        bl.lean_checks_run = static_cast<uint32_t>(r.read_nat0());
        bl.mdl_active_before = r.read_u64();
        bl.mdl_active_after = r.read_u64();
        st.budget_ledger[i] = std::move(bl);
    }

    uint64_t nnt = r.read_nat0();
    st.negative_transfers.resize(static_cast<size_t>(nnt));
    for (size_t i = 0; i < static_cast<size_t>(nnt); ++i) {
        NegativeTransferEntry nt;
        nt.event_id = r.read_string();
        nt.epoch = static_cast<uint32_t>(r.read_nat0());
        nt.candidate_id = r.read_string();
        nt.probe_id = r.read_string();
        nt.expected_value = r.read_signed_int();
        nt.observed_value = r.read_signed_int();
        nt.ticks_before = r.read_u64();
        nt.ticks_after = r.read_u64();
        nt.action_taken = r.read_string();
        st.negative_transfers[i] = std::move(nt);
    }
    return st;
}

// ============================================================================
// P0-05: Complete Active Computational Structure MDL Ledger (Zero Unbilled State Channels)
// Bills: (1) all Active & transitively CallOrgan-reachable historical organs,
//        (2) full task routing table including fallbacks,
//        (3) active rewrite laws, accepted algebras, and quotient structures,
//        (4) ALL active LearnerOrgans, LearnerTopologyEdges, stage, guidance bit, & 11 op priors.
// ============================================================================
inline std::vector<const OrganPayload*> collect_transitively_active_organs(const OrganomeState& st) {
    std::set<uint32_t> billed_ids;
    std::vector<uint32_t> worklist;
    auto enqueue = [&](uint32_t oid) {
        if (billed_ids.insert(oid).second) worklist.push_back(oid);
    };

    for (const auto& o : st.organs) {
        const auto* se = st.find_status(o.id);
        if (se && se->state == LifecycleState::Active) enqueue(o.id);
    }
    for (const auto& rt : st.routing_table) {
        if (rt.active_organ_id >= 0) enqueue(static_cast<uint32_t>(rt.active_organ_id));
    }

    auto scan_ast_calls = [&](const AstProgram& p) {
        for (const auto& nd : p.nodes) {
            if (nd.op == AstOp::CallOrgan && nd.organ_id >= 0) {
                enqueue(static_cast<uint32_t>(nd.organ_id));
            }
        }
    };
    for (const auto& l : st.laws) {
        if (l.active) {
            scan_ast_calls(l.guard_ast);
            scan_ast_calls(l.pattern_ast);
            scan_ast_calls(l.replacement_ast);
        }
    }
    for (const auto& lo : st.learner.learner_organs) {
        if (lo.state == LifecycleState::Active) scan_ast_calls(lo.ast);
    }

    // Transitive closure over CallOrgan inside billed organs (bills Superseded historical organs if called!)
    size_t idx = 0;
    while (idx < worklist.size()) {
        uint32_t oid = worklist[idx++];
        for (const auto& o : st.organs) {
            if (o.id == oid) {
                scan_ast_calls(o.ast);
                break;
            }
        }
    }

    std::vector<const OrganPayload*> result;
    for (const auto& o : st.organs) {
        if (billed_ids.count(o.id)) result.push_back(&o);
    }
    return result;
}

inline void encode_active_computational_core(BitWriter& w, const OrganomeState& st) {
    auto billed_organs = collect_transitively_active_organs(st);
    w.write_nat0(billed_organs.size());
    for (const auto* o : billed_organs) {
        w.write_nat0(o->id);
        encode_ast_program(w, o->ast);
    }

    w.write_nat0(st.routing_table.size());
    for (const auto& rt : st.routing_table) {
        w.write_nat0(rt.task_idx);
        w.write_signed_int(rt.active_organ_id);
        w.write_signed_int(rt.fallback_organ_id);
    }

    std::vector<const LearnedLaw*> act_laws;
    for (const auto& l : st.laws) {
        if (l.active) act_laws.push_back(&l);
    }
    w.write_nat0(act_laws.size());
    for (const auto* l : act_laws) {
        w.write_nat0(l->id);
        w.write_uint(l->num_holes & 0x0Fu, 4);
        encode_ast_program(w, l->guard_ast);
        encode_ast_program(w, l->pattern_ast);
        encode_ast_program(w, l->replacement_ast);
    }

    std::vector<const AlgebraicObjectRecord*> acc_algs;
    for (const auto& a : st.algebras) {
        if (a.status == "accepted") acc_algs.push_back(&a);
    }
    w.write_nat0(acc_algs.size());
    for (const auto* a : acc_algs) {
        w.write_string(a->id);
        w.write_nat0(a->dimension);
        w.write_nat0(a->mul_ops_per_step);
        w.write_string(a->domain_guard);
    }

    w.write_nat0(st.quotients.size());
    for (const auto& q : st.quotients) {
        w.write_string(q.id);
        w.write_string(q.equivalence_relation);
        w.write_nat0(q.num_classes);
    }

    // Complete billable learner decision structure: active organs, active topology edges, stage, guidance, and op priors
    std::set<uint32_t> act_learner_ids;
    std::vector<const LearnerOrgan*> act_lorg;
    for (const auto& lo : st.learner.learner_organs) {
        if (lo.state == LifecycleState::Active) {
            act_learner_ids.insert(lo.id);
            act_lorg.push_back(&lo);
        }
    }
    w.write_nat0(act_lorg.size());
    for (const auto* lo : act_lorg) {
        w.write_nat0(lo->id);
        w.write_uint(static_cast<uint64_t>(lo->role) & 0x03u, 2);
        encode_ast_program(w, lo->ast);
    }
    std::vector<const LearnerTopologyEdge*> act_edges;
    for (const auto& e : st.learner.topology_edges) {
        if (act_learner_ids.count(e.from_organ_id) && act_learner_ids.count(e.to_organ_id)) {
            act_edges.push_back(&e);
        }
    }
    w.write_nat0(act_edges.size());
    for (const auto* e : act_edges) {
        w.write_nat0(e->from_organ_id);
        w.write_nat0(e->to_organ_id);
        w.write_string(e->channel);
    }
    w.write_uint(st.learner.stage_id & 0x0Fu, 4);
    w.write_uint(st.learner.bottleneck_guidance_enabled ? 1u : 0u, 1);
    for (uint16_t wt : st.learner.op_prior_weights) w.write_uint(wt & 0x3FFu, 10);
}

struct MdlBreakdown {
    uint64_t l_active_organs_bits{0};
    uint64_t l_active_routes_bits{0};
    uint64_t l_active_laws_algebras_bits{0};
    uint64_t l_active_learner_bits{0};
    uint64_t l_active_bits{0};
    uint64_t l_archive_bits{0};
    uint64_t l_constitution_bits{0};
    uint64_t l_laws_bits{0};
    uint64_t l_learner_bits{0};
    bool     kraft_roundtrip_ok{false};
    bool     full_state_lossless_eq_ok{false};
    bool     prefix_free_canary_ok{false};
};

inline MdlBreakdown compute_mdl_and_verify_kraft(
    const OrganomeState& st, uint64_t constitution_bits = 0) {
    MdlBreakdown b;
    b.l_constitution_bits = constitution_bits;

    BitWriter full_w, active_w, lr_w;
    encode_full_organome(full_w, st);
    encode_active_computational_core(active_w, st);
    encode_learner_state(lr_w, st.learner);

    b.l_archive_bits = full_w.bit_length();
    b.l_active_bits = active_w.bit_length();
    for (const auto* o : collect_transitively_active_organs(st)) {
        b.l_active_organs_bits += ast_bit_length(o->ast);
    }
    for (const auto& l : st.laws) {
        if (l.active) {
            uint64_t lb = ast_bit_length(l.guard_ast) + ast_bit_length(l.pattern_ast) + ast_bit_length(l.replacement_ast);
            b.l_laws_bits += lb;
            b.l_active_laws_algebras_bits += lb;
        }
    }
    for (const auto& lo : st.learner.learner_organs) {
        if (lo.state == LifecycleState::Active) b.l_active_learner_bits += ast_bit_length(lo.ast);
    }
    b.l_active_learner_bits += st.learner.topology_edges.size() * 32ULL + 115ULL;
    b.l_active_routes_bits = st.routing_table.size() * 24ULL;
    b.l_learner_bits = lr_w.bit_length();

    try {
        BitReader br(full_w.bits());
        OrganomeState dec = decode_full_organome(br);
        BitWriter re_w;
        encode_full_organome(re_w, dec);
        b.full_state_lossless_eq_ok = br.at_end() && strict_equals(dec, st);
        b.kraft_roundtrip_ok = b.full_state_lossless_eq_ok && (re_w.bits() == full_w.bits());

        static const std::vector<uint8_t> kCanary = {1, 0, 1, 1, 0, 0, 1, 0, 1, 1, 1, 0, 1};
        BitWriter cw;
        cw.append_bits(full_w.bits());
        cw.append_bits(kCanary);
        BitReader cbr(cw.bits());
        OrganomeState cdec = decode_full_organome(cbr);
        b.prefix_free_canary_ok = strict_equals(cdec, st) && (cbr.remaining_bits() == kCanary);
    } catch (...) {
        b.full_state_lossless_eq_ok = false;
        b.kraft_roundtrip_ok = false;
        b.prefix_free_canary_ok = false;
    }
    return b;
}

} // namespace fn_exp

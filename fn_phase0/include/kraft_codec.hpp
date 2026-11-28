#pragma once

#include "bare_ast_vm.hpp"

#include <cstdint>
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

    std::vector<uint8_t> remaining_bits() const {
        return std::vector<uint8_t>(bits_.begin() + static_cast<ptrdiff_t>(pos_), bits_.end());
    }

    bool at_end() const noexcept { return pos_ == bits_.size(); }
    size_t pos() const noexcept { return pos_; }

private:
    const std::vector<uint8_t>& bits_;
    size_t pos_{0};
};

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
        return id == o.id && active == o.active && num_holes == o.num_holes &&
               guard_ast == o.guard_ast && pattern_ast == o.pattern_ast &&
               replacement_ast == o.replacement_ast;
    }
};

struct LearnerMechanismState {
    // 1. Innate Fixed Constitutional Mechanisms (immutable)
    bool     innate_free_enumerator{true};
    bool     innate_checked_i128_vm{true};
    bool     innate_lean_verifier_gate{true};
    bool     innate_first_order_unifier{true};

    // 2. Acquired Diagnostic Probes & Structural Detectors
    bool     probe_self_comp_closure{false};
    bool     probe_finite_diff_monotone{false};
    bool     probe_quotient_fiber_step{false};
    bool     probe_finite_orbit_cycle{false};
    bool     probe_bilinear_separation{false};

    // 3. Mutable Policy State & Production Priors
    uint8_t  stage_id{0};
    bool     bottleneck_guidance_enabled{false};
    std::array<uint16_t, 11> op_prior_weights{10, 10, 10, 10, 10, 10, 10, 10, 10, 10, 10};

    uint64_t probe_mask() const noexcept {
        return (probe_self_comp_closure ? 1ULL : 0ULL) |
               (probe_finite_diff_monotone ? 2ULL : 0ULL) |
               (probe_quotient_fiber_step ? 4ULL : 0ULL) |
               (probe_finite_orbit_cycle ? 8ULL : 0ULL) |
               (probe_bilinear_separation ? 16ULL : 0ULL) |
               (bottleneck_guidance_enabled ? 32ULL : 0ULL);
    }

    bool operator==(const LearnerMechanismState& o) const {
        return stage_id == o.stage_id &&
               probe_self_comp_closure == o.probe_self_comp_closure &&
               probe_finite_diff_monotone == o.probe_finite_diff_monotone &&
               probe_quotient_fiber_step == o.probe_quotient_fiber_step &&
               probe_finite_orbit_cycle == o.probe_finite_orbit_cycle &&
               probe_bilinear_separation == o.probe_bilinear_separation &&
               bottleneck_guidance_enabled == o.bottleneck_guidance_enabled &&
               op_prior_weights == o.op_prior_weights;
    }
};

struct AlgebraicObjectRecord {
    std::string id;
    std::string kind;
    uint32_t    dimension{0};
    uint32_t    mul_ops_per_step{0};
    std::string status;
    std::string domain_guard;
    std::string discovered_at_event;
    std::string notes;
};

struct QuotientSpaceRecord {
    std::string id;
    std::string equivalence_relation;
    std::string quotient_space;
    uint32_t    num_classes{0};
    std::string discovered_at_event;
};

struct CounterexampleRecord {
    std::string event_id;
    std::string target_id;
    std::string predicate_tested;
    std::string witness_inputs;
    std::string reason;
};

struct ProvenanceRecord {
    std::string artifact_kind;
    uint32_t    artifact_id{0};
    std::string origin;
    std::string source_event_id;
    std::string parent_refs;
};

struct OrganomeState {
    std::string                   constitution_sha256;
    std::vector<OrganPayload>     organs;         // Layer 2: Write-Once Immutable
    std::vector<ProofCertRecord>  proof_certs;    // Layer 3: Write-Once Append-Only
    std::vector<LineageEdge>      lineage;        // Layer 4: Append-Only
    std::vector<ActiveStatusEntry> status_index;  // Layer 5: Versioned CoW Index
    std::vector<TaskRouteEntry>   routing_table;  // Layer 6: Atomic Task Routing Table
    std::vector<LearnedLaw>       laws;           // Pure-data rewrite laws
    LearnerMechanismState         learner;        // Layer 7: Controlled Evolvable Learner

    std::vector<AlgebraicObjectRecord> algebras;
    std::vector<QuotientSpaceRecord>   quotients;
    std::vector<CounterexampleRecord>  counterexamples;
    std::vector<ProvenanceRecord>      provenance;

    uint32_t epoch{0};
    std::string stage_name{"S00_initial"};
    uint64_t rng_state{0x9E3779B97F4A7C15ULL};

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

inline void encode_organome(BitWriter& w, const OrganomeState& st, bool active_only = false) {
    std::vector<const OrganPayload*> sel_organs;
    for (const auto& o : st.organs) {
        const auto* st_entry = st.find_status(o.id);
        bool is_act = (!st_entry || st_entry->state == LifecycleState::Active);
        if (!active_only || is_act) sel_organs.push_back(&o);
    }
    w.write_nat0(sel_organs.size());
    for (const auto* o : sel_organs) {
        w.write_nat0(o->id);
        encode_ast_program(w, o->ast);
    }

    w.write_nat0(st.status_index.size());
    for (const auto& s : st.status_index) {
        w.write_nat0(s.organ_id);
        w.write_uint(static_cast<uint64_t>(s.state) & 0x03u, 2);
        w.write_signed_int(s.superseded_by);
    }

    w.write_nat0(st.routing_table.size());
    for (const auto& rt : st.routing_table) {
        w.write_nat0(rt.task_idx);
        w.write_signed_int(rt.active_organ_id);
    }

    std::vector<const LearnedLaw*> sel_laws;
    for (const auto& l : st.laws) {
        if (!active_only || l.active) sel_laws.push_back(&l);
    }
    w.write_nat0(sel_laws.size());
    for (const auto* l : sel_laws) {
        w.write_nat0(l->id);
        w.write_uint(l->active ? 1u : 0u, 1);
        w.write_uint(l->num_holes & 0x0Fu, 4);
        encode_ast_program(w, l->guard_ast);
        encode_ast_program(w, l->pattern_ast);
        encode_ast_program(w, l->replacement_ast);
    }

    w.write_uint(st.learner.stage_id & 0x0Fu, 4);
    w.write_uint(st.learner.probe_mask() & 0x3Fu, 6);
    for (uint16_t wt : st.learner.op_prior_weights) w.write_uint(wt & 0x3FFu, 10);
}

inline OrganomeState decode_organome(BitReader& r) {
    OrganomeState st;
    uint64_t no = r.read_nat0();
    st.organs.resize(static_cast<size_t>(no));
    for (size_t i = 0; i < static_cast<size_t>(no); ++i) {
        OrganPayload o;
        o.id = static_cast<uint32_t>(r.read_nat0());
        o.ast = decode_ast_program(r);
        o.ast_sha256 = compute_ast_sha256(o.ast);
        o.code_bits = ast_bit_length(o.ast);
        st.organs[i] = std::move(o);
    }
    uint64_t ns = r.read_nat0();
    st.status_index.resize(static_cast<size_t>(ns));
    for (size_t i = 0; i < static_cast<size_t>(ns); ++i) {
        st.status_index[i].organ_id = static_cast<uint32_t>(r.read_nat0());
        st.status_index[i].state = static_cast<LifecycleState>(r.read_uint(2));
        st.status_index[i].superseded_by = static_cast<int32_t>(r.read_signed_int());
    }
    uint64_t nr = r.read_nat0();
    st.routing_table.resize(static_cast<size_t>(nr));
    for (size_t i = 0; i < static_cast<size_t>(nr); ++i) {
        st.routing_table[i].task_idx = static_cast<uint32_t>(r.read_nat0());
        st.routing_table[i].active_organ_id = static_cast<int32_t>(r.read_signed_int());
    }
    uint64_t nl = r.read_nat0();
    st.laws.resize(static_cast<size_t>(nl));
    for (size_t i = 0; i < static_cast<size_t>(nl); ++i) {
        LearnedLaw l;
        l.id = static_cast<uint32_t>(r.read_nat0());
        l.active = (r.read_uint(1) == 1u);
        l.num_holes = static_cast<uint8_t>(r.read_uint(4));
        l.guard_ast = decode_ast_program(r);
        l.pattern_ast = decode_ast_program(r);
        l.replacement_ast = decode_ast_program(r);
        l.code_bits = ast_bit_length(l.guard_ast) + ast_bit_length(l.pattern_ast) + ast_bit_length(l.replacement_ast);
        st.laws[i] = std::move(l);
    }
    st.learner.stage_id = static_cast<uint8_t>(r.read_uint(4));
    uint64_t pm = r.read_uint(6);
    st.learner.probe_self_comp_closure = (pm & 1ULL) != 0;
    st.learner.probe_finite_diff_monotone = (pm & 2ULL) != 0;
    st.learner.probe_quotient_fiber_step = (pm & 4ULL) != 0;
    st.learner.probe_finite_orbit_cycle = (pm & 8ULL) != 0;
    st.learner.probe_bilinear_separation = (pm & 16ULL) != 0;
    st.learner.bottleneck_guidance_enabled = (pm & 32ULL) != 0;
    for (uint16_t& wt : st.learner.op_prior_weights) wt = static_cast<uint16_t>(r.read_uint(10));
    return st;
}

struct MdlBreakdown {
    uint64_t l_active_bits{0};
    uint64_t l_archive_bits{0};
    uint64_t l_constitution_bits{0};
    uint64_t l_laws_bits{0};
    uint64_t l_learner_bits{0};
    bool     kraft_roundtrip_ok{false};
    bool     prefix_free_canary_ok{false};
};

inline MdlBreakdown compute_mdl_and_verify_kraft(
    const OrganomeState& st, uint64_t constitution_bits = 0) {
    MdlBreakdown b;
    b.l_constitution_bits = constitution_bits;

    BitWriter full_w, active_w;
    encode_organome(full_w, st, false);
    encode_organome(active_w, st, true);

    b.l_archive_bits = full_w.bit_length();
    b.l_active_bits = active_w.bit_length();
    for (const auto& l : st.laws) {
        if (l.active) b.l_laws_bits += ast_bit_length(l.guard_ast) + ast_bit_length(l.pattern_ast) + ast_bit_length(l.replacement_ast);
    }
    b.l_learner_bits = 4 + 6 + 11 * 10;

    try {
        BitReader br(full_w.bits());
        OrganomeState dec = decode_organome(br);
        BitWriter re_w;
        encode_organome(re_w, dec, false);
        b.kraft_roundtrip_ok = br.at_end() && (re_w.bits() == full_w.bits());

        static const std::vector<uint8_t> kCanary = {1, 0, 1, 1, 0, 0, 1, 0, 1, 1, 1, 0, 1};
        BitWriter cw;
        cw.append_bits(full_w.bits());
        cw.append_bits(kCanary);
        BitReader cbr(cw.bits());
        OrganomeState cdec = decode_organome(cbr);
        BitWriter cre_w;
        encode_organome(cre_w, cdec, false);
        b.prefix_free_canary_ok = (cre_w.bits() == full_w.bits()) && (cbr.remaining_bits() == kCanary);
    } catch (...) {
        b.kraft_roundtrip_ok = false;
        b.prefix_free_canary_ok = false;
    }
    return b;
}

} // namespace fn_exp

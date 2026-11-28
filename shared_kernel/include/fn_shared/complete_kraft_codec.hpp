#pragma once

#include "unified_ast_vm.hpp"

#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

namespace fn_shared {

class BitWriter {
public:
    std::vector<uint8_t> bits{};

    void push_bit(uint8_t b) { bits.push_back(b ? 1u : 0u); }

    void push_uint(uint64_t val, uint8_t width) {
        for (int i = static_cast<int>(width) - 1; i >= 0; --i) {
            push_bit(static_cast<uint8_t>((val >> i) & 1ULL));
        }
    }

    void push_elias_pos(uint64_t n) {
        if (n == 0u) throw std::runtime_error("push_elias_pos requires n >= 1");
        uint32_t k = 0u;
        uint64_t tmp = n;
        while (tmp > 1u) { ++k; tmp >>= 1; }
        for (uint32_t i = 0u; i < k; ++i) push_bit(0u);
        push_uint(n, static_cast<uint8_t>(k + 1u));
    }

    void push_nat0(uint64_t n) { push_elias_pos(n + 1u); }

    void push_int64(int64_t v) {
        uint64_t zz = (v >= 0) ? (static_cast<uint64_t>(v) * 2u)
                               : (static_cast<uint64_t>(-(v + 1)) * 2u + 1u);
        push_elias_pos(zz + 1u);
    }

    void push_bool(bool b) { push_bit(b ? 1u : 0u); }

    void push_string(const std::string& s) {
        push_nat0(s.size());
        for (unsigned char c : s) push_uint(c, 8u);
    }

    void push_u64_exact(uint64_t v) { push_uint(v, 64u); }
};

class BitReader {
public:
    const std::vector<uint8_t>& bits;
    size_t pos{0};

    explicit BitReader(const std::vector<uint8_t>& b) : bits(b), pos(0) {}

    uint8_t read_bit() {
        if (pos >= bits.size()) throw std::runtime_error("BitReader EOF");
        return bits[pos++] & 1u;
    }

    uint64_t read_uint(uint8_t width) {
        uint64_t v = 0u;
        for (uint8_t i = 0u; i < width; ++i) {
            v = (v << 1) | static_cast<uint64_t>(read_bit());
        }
        return v;
    }

    uint64_t read_elias_pos() {
        uint32_t k = 0u;
        while (read_bit() == 0u) {
            ++k;
            if (k > 62u) throw std::runtime_error("Corrupt Elias gamma prefix");
        }
        uint64_t v = 1u;
        for (uint32_t i = 0u; i < k; ++i) {
            v = (v << 1) | static_cast<uint64_t>(read_bit());
        }
        return v;
    }

    uint64_t read_nat0() { return read_elias_pos() - 1u; }

    int64_t read_int64() {
        uint64_t zz = read_elias_pos() - 1u;
        if ((zz & 1ULL) == 0ULL) return static_cast<int64_t>(zz >> 1);
        return -static_cast<int64_t>((zz - 1u) >> 1) - 1;
    }

    bool read_bool() { return read_bit() != 0u; }

    std::string read_string() {
        uint64_t len = read_nat0();
        if (len > (1ULL << 22)) throw std::runtime_error("String length exceeds codec cap");
        std::string out(static_cast<size_t>(len), '\0');
        for (uint64_t i = 0u; i < len; ++i) {
            out[static_cast<size_t>(i)] = static_cast<char>(read_uint(8u));
        }
        return out;
    }

    uint64_t read_u64_exact() { return read_uint(64u); }
};

inline void encode_ast(BitWriter& bw, const AstProgram& p) {
    bw.push_uint(p.param_argc, 4u);
    bw.push_uint(p.return_arity, 4u);
    bw.push_uint(static_cast<uint64_t>(p.dsl_tier), 2u);
    bw.push_uint(static_cast<uint64_t>(p.default_carrier), 4u);
    bw.push_u64_exact(p.default_modulus);
    bw.push_int64(p.root);
    bw.push_nat0(p.nodes.size());
    for (const auto& n : p.nodes) {
        bw.push_uint(static_cast<uint64_t>(n.op), 4u);
        bw.push_uint(n.subop, 8u);
        bw.push_uint(static_cast<uint64_t>(n.carrier), 4u);
        bw.push_uint(static_cast<uint64_t>(n.node_tier), 2u);
        bw.push_int64(n.region);
        bw.push_int64(n.bound_slot);
        bw.push_u64_exact(n.modulus);
        bw.push_int64(n.imm);
        for (int i = 0; i < 4; ++i) bw.push_int64(n.ch[static_cast<size_t>(i)]);
    }
}

inline AstProgram decode_ast(BitReader& br) {
    AstProgram p;
    p.param_argc = static_cast<uint8_t>(br.read_uint(4u));
    p.return_arity = static_cast<uint8_t>(br.read_uint(4u));
    p.dsl_tier = static_cast<DslTier>(br.read_uint(2u));
    p.default_carrier = static_cast<CarrierTag>(br.read_uint(4u));
    p.default_modulus = br.read_u64_exact();
    p.root = static_cast<int32_t>(br.read_int64());
    uint64_t n = br.read_nat0();
    if (n > 100000u) throw std::runtime_error("Corrupt AST node count");
    p.nodes.resize(static_cast<size_t>(n));
    for (uint64_t i = 0u; i < n; ++i) {
        AstNode node;
        node.op = static_cast<AstOp>(br.read_uint(4u));
        node.subop = static_cast<uint8_t>(br.read_uint(8u));
        node.carrier = static_cast<CarrierTag>(br.read_uint(4u));
        node.node_tier = static_cast<DslTier>(br.read_uint(2u));
        node.region = static_cast<int8_t>(br.read_int64());
        node.bound_slot = static_cast<int8_t>(br.read_int64());
        node.modulus = br.read_u64_exact();
        node.imm = br.read_int64();
        for (int c = 0; c < 4; ++c) node.ch[static_cast<size_t>(c)] = static_cast<int32_t>(br.read_int64());
        p.nodes[static_cast<size_t>(i)] = node;
    }
    return p;
}

inline uint64_t ast_bit_length(const AstProgram& p) {
    BitWriter bw;
    encode_ast(bw, p);
    return static_cast<uint64_t>(bw.bits.size());
}

inline void encode_organ_payload(BitWriter& bw, const OrganPayload& o) {
    bw.push_nat0(o.id);
    bw.push_string(o.name);
    bw.push_uint(static_cast<uint64_t>(o.mut_stage), 2u);
    bw.push_uint(static_cast<uint64_t>(o.knowledge), 3u);
    bw.push_uint(static_cast<uint64_t>(o.topo), 4u);
    bw.push_nat0(o.birth_epoch);
    bw.push_nat0(o.parents.size());
    for (uint32_t pid : o.parents) bw.push_nat0(pid);
    encode_ast(bw, o.ast);
    bw.push_string(o.ast_sha256);
    bw.push_u64_exact(o.page_id);
    bw.push_u64_exact(o.l2_start_page);
    bw.push_nat0(o.l2_page_count);
}

inline OrganPayload decode_organ_payload(BitReader& br) {
    OrganPayload o;
    o.id = static_cast<uint32_t>(br.read_nat0());
    o.name = br.read_string();
    o.mut_stage = static_cast<MutStage>(br.read_uint(2u));
    o.knowledge = static_cast<KnowledgeStatus>(br.read_uint(3u));
    o.topo = static_cast<TopoKind>(br.read_uint(4u));
    o.birth_epoch = static_cast<uint32_t>(br.read_nat0());
    uint64_t np = br.read_nat0();
    o.parents.resize(static_cast<size_t>(np));
    for (uint64_t i = 0u; i < np; ++i) o.parents[static_cast<size_t>(i)] = static_cast<uint32_t>(br.read_nat0());
    o.ast = decode_ast(br);
    o.ast_sha256 = br.read_string();
    o.page_id = br.read_u64_exact();
    o.l2_start_page = br.read_u64_exact();
    o.l2_page_count = static_cast<uint32_t>(br.read_nat0());
    return o;
}

inline void encode_law(BitWriter& bw, const LearnedLaw& l) {
    bw.push_nat0(l.id);
    bw.push_string(l.name);
    bw.push_bool(l.active);
    bw.push_uint(l.num_holes, 4u);
    bw.push_string(l.origin);
    bw.push_string(l.lean_theorem);
    encode_ast(bw, l.guard_ast);
    encode_ast(bw, l.pattern_ast);
    encode_ast(bw, l.replacement_ast);
}

inline LearnedLaw decode_law(BitReader& br) {
    LearnedLaw l;
    l.id = static_cast<uint32_t>(br.read_nat0());
    l.name = br.read_string();
    l.active = br.read_bool();
    l.num_holes = static_cast<uint8_t>(br.read_uint(4u));
    l.origin = br.read_string();
    l.lean_theorem = br.read_string();
    l.guard_ast = decode_ast(br);
    l.pattern_ast = decode_ast(br);
    l.replacement_ast = decode_ast(br);
    return l;
}

inline void encode_learner_state(BitWriter& bw, const LearnerMechanismState& lr) {
    bw.push_bool(lr.innate_free_enumerator);
    bw.push_bool(lr.innate_four_carrier_vm);
    bw.push_bool(lr.innate_lean_verifier_gate);
    bw.push_bool(lr.innate_anti_unifier);

    bw.push_nat0(lr.learner_organs.size());
    for (const auto& lo : lr.learner_organs) {
        bw.push_nat0(lo.id);
        bw.push_string(lo.label);
        bw.push_uint(static_cast<uint64_t>(lo.role), 2u);
        encode_ast(bw, lo.ast);
        bw.push_uint(static_cast<uint64_t>(lo.knowledge), 3u);
        bw.push_nat0(lo.birth_epoch);
        bw.push_string(lo.birth_event_id);
        bw.push_string(lo.ast_sha256);
    }

    bw.push_nat0(lr.topology_edges.size());
    for (const auto& te : lr.topology_edges) {
        bw.push_nat0(te.from_organ_id);
        bw.push_nat0(te.to_organ_id);
        bw.push_string(te.channel);
    }

    bw.push_u64_exact(lr.splitmix64_seed);
    bw.push_u64_exact(lr.splitmix64_state);
    bw.push_nat0(lr.enumerator_cursor);
    bw.push_nat0(lr.evaluated_candidates);
    bw.push_nat0(lr.explored_hashes.size());
    for (const auto& eh : lr.explored_hashes) bw.push_string(eh);
    bw.push_nat0(lr.pending_hashes.size());
    for (const auto& ph : lr.pending_hashes) bw.push_string(ph);

    bw.push_uint(lr.stage_id, 6u);
    bw.push_bool(lr.bottleneck_guidance_enabled);
    for (uint16_t wt : lr.op_prior_weights) bw.push_uint(wt & 0x3FFu, 10u);
    bw.push_nat0(lr.mdl_bits_budget);
    bw.push_string(lr.active_policy);
}

inline LearnerMechanismState decode_learner_state(BitReader& br) {
    LearnerMechanismState lr;
    lr.innate_free_enumerator = br.read_bool();
    lr.innate_four_carrier_vm = br.read_bool();
    lr.innate_lean_verifier_gate = br.read_bool();
    lr.innate_anti_unifier = br.read_bool();

    uint64_t nlo = br.read_nat0();
    lr.learner_organs.resize(static_cast<size_t>(nlo));
    for (uint64_t i = 0u; i < nlo; ++i) {
        LearnerOrgan lo;
        lo.id = static_cast<uint32_t>(br.read_nat0());
        lo.label = br.read_string();
        lo.role = static_cast<LearnerOrganRole>(br.read_uint(2u));
        lo.ast = decode_ast(br);
        lo.knowledge = static_cast<KnowledgeStatus>(br.read_uint(3u));
        lo.birth_epoch = static_cast<uint32_t>(br.read_nat0());
        lo.birth_event_id = br.read_string();
        lo.ast_sha256 = br.read_string();
        lr.learner_organs[static_cast<size_t>(i)] = std::move(lo);
    }

    uint64_t nte = br.read_nat0();
    lr.topology_edges.resize(static_cast<size_t>(nte));
    for (uint64_t i = 0u; i < nte; ++i) {
        LearnerTopologyEdge te;
        te.from_organ_id = static_cast<uint32_t>(br.read_nat0());
        te.to_organ_id = static_cast<uint32_t>(br.read_nat0());
        te.channel = br.read_string();
        lr.topology_edges[static_cast<size_t>(i)] = std::move(te);
    }

    lr.splitmix64_seed = br.read_u64_exact();
    lr.splitmix64_state = br.read_u64_exact();
    lr.enumerator_cursor = static_cast<uint32_t>(br.read_nat0());
    lr.evaluated_candidates = br.read_nat0();
    uint64_t neh = br.read_nat0();
    lr.explored_hashes.resize(static_cast<size_t>(neh));
    for (uint64_t i = 0u; i < neh; ++i) lr.explored_hashes[static_cast<size_t>(i)] = br.read_string();
    uint64_t nph = br.read_nat0();
    lr.pending_hashes.resize(static_cast<size_t>(nph));
    for (uint64_t i = 0u; i < nph; ++i) lr.pending_hashes[static_cast<size_t>(i)] = br.read_string();

    lr.stage_id = static_cast<uint8_t>(br.read_uint(6u));
    lr.bottleneck_guidance_enabled = br.read_bool();
    for (uint16_t& wt : lr.op_prior_weights) wt = static_cast<uint16_t>(br.read_uint(10u));
    lr.mdl_bits_budget = br.read_nat0();
    lr.active_policy = br.read_string();
    return lr;
}

inline void encode_system_state(BitWriter& bw, const SystemState& s) {
    bw.push_nat0(s.schema_version);
    bw.push_uint(static_cast<uint64_t>(s.dsl_tier), 2u);
    bw.push_nat0(s.epoch);
    bw.push_string(s.stage_name);
    bw.push_string(s.constitution_sha256);

    bw.push_nat0(s.organs.size());
    for (const auto& o : s.organs) encode_organ_payload(bw, o);

    bw.push_nat0(s.status_index.size());
    for (const auto& se : s.status_index) {
        bw.push_nat0(se.organ_id);
        bw.push_uint(static_cast<uint64_t>(se.mut_stage), 2u);
        bw.push_uint(static_cast<uint64_t>(se.knowledge), 3u);
        bw.push_uint(se.active_flag, 2u);
        bw.push_nat0(se.updated_epoch);
    }

    bw.push_nat0(s.routing_table.size());
    for (const auto& re : s.routing_table) {
        bw.push_nat0(re.task_id);
        bw.push_int64(re.organ_id);
        bw.push_nat0(re.updated_epoch);
    }

    bw.push_nat0(s.lineage.size());
    for (const auto& le : s.lineage) {
        bw.push_nat0(le.seq_no);
        bw.push_string(le.event_id);
        bw.push_int64(le.parent_organ_id);
        bw.push_int64(le.child_organ_id);
        bw.push_string(le.relation);
        bw.push_nat0(le.epoch);
    }

    bw.push_nat0(s.laws.size());
    for (const auto& l : s.laws) encode_law(bw, l);

    bw.push_nat0(s.algebras.size());
    for (const auto& a : s.algebras) {
        bw.push_nat0(a.id);
        bw.push_string(a.name);
        bw.push_string(a.carrier_name);
        bw.push_u64_exact(a.modulus);
        bw.push_nat0(a.axioms.size());
        for (const auto& ax : a.axioms) bw.push_string(ax);
        bw.push_bool(a.verified_in_lean);
        bw.push_string(a.lean_theorem);
        bw.push_nat0(a.source_organs.size());
        for (uint32_t x : a.source_organs) bw.push_nat0(x);
    }

    bw.push_nat0(s.quotients.size());
    for (const auto& q : s.quotients) {
        bw.push_nat0(q.id);
        bw.push_string(q.name);
        bw.push_string(q.projection_desc);
        bw.push_string(q.induced_dynamics_desc);
        bw.push_string(q.observable_desc);
        bw.push_bool(q.non_trivial);
        bw.push_bool(q.surjective);
        bw.push_nat0(q.cert_labels.size());
        for (const auto& lbl : q.cert_labels) bw.push_string(lbl);
        bw.push_nat0(q.bound_organ_id);
        bw.push_nat0(q.full_dynamics_organ_id);
        bw.push_nat0(q.projection_organ_id);
        bw.push_nat0(q.quotient_dynamics_organ_id);
        bw.push_string(q.lean_theorem);
    }

    bw.push_nat0(s.certs.size());
    for (const auto& c : s.certs) {
        bw.push_nat0(c.organ_id);
        bw.push_string(c.target_ast_sha256);
        bw.push_uint(static_cast<uint64_t>(c.semantic), 2u);
        bw.push_uint(static_cast<uint64_t>(c.safety), 2u);
        bw.push_uint(static_cast<uint64_t>(c.termination), 2u);
        bw.push_uint(static_cast<uint64_t>(c.resource), 2u);
        bw.push_string(c.lean_theorem);
        bw.push_nat0(c.max_nodes_checked);
        bw.push_nat0(c.max_ticks_bound);
        bw.push_nat0(c.multiset_tags.size());
        for (const auto& t : c.multiset_tags) bw.push_string(t);
        bw.push_uint(static_cast<uint64_t>(c.spec_kind), 5u);
        bw.push_string(c.domain_guard);
        bw.push_string(c.cert_id);
        bw.push_uint(static_cast<uint64_t>(c.evidence_level), 2u);
        bw.push_nat0(c.issued_epoch);
        bw.push_bool(c.lean_verified);
        bw.push_bool(c.cpp_diff_verified);
        bw.push_string(c.referee_receipt_sha256);
    }

    bw.push_nat0(s.counterexamples.size());
    for (const auto& ce : s.counterexamples) {
        bw.push_nat0(ce.id);
        bw.push_nat0(ce.law_or_organ_id);
        bw.push_string(ce.description);
        bw.push_nat0(ce.witness_inputs.size());
        for (int64_t w : ce.witness_inputs) bw.push_int64(w);
        bw.push_string(ce.expected_str);
        bw.push_string(ce.observed_str);
        bw.push_bool(ce.resolved);
    }

    bw.push_nat0(s.provenance.size());
    for (const auto& pr : s.provenance) {
        bw.push_nat0(pr.seq_no);
        bw.push_string(pr.artifact_kind);
        bw.push_nat0(pr.artifact_id);
        bw.push_string(pr.origin);
        bw.push_string(pr.evidence_sha256);
        bw.push_string(pr.source_event_id);
        bw.push_nat0(pr.parent_artifact_ids.size());
        for (uint32_t pa : pr.parent_artifact_ids) bw.push_nat0(pa);
    }

    bw.push_u64_exact(s.rng_state.seed);
    bw.push_u64_exact(s.rng_state.s0);
    bw.push_u64_exact(s.rng_state.s1);
    bw.push_nat0(s.rng_state.draws);

    bw.push_nat0(s.search_state.frontier_size);
    bw.push_nat0(s.search_state.hypotheses_tested);
    bw.push_nat0(s.search_state.active_max_nodes);
    bw.push_nat0(s.search_state.active_lambda);
    bw.push_nat0(s.search_state.frontier_items.size());
    for (const auto& fi : s.search_state.frontier_items) bw.push_string(fi);

    encode_learner_state(bw, s.learner_state);

    bw.push_nat0(s.budget_ledger.size());
    for (const auto& bl : s.budget_ledger) {
        bw.push_nat0(bl.seq_no);
        bw.push_string(bl.event_id);
        bw.push_nat0(bl.epoch);
        bw.push_string(bl.stage_name);
        bw.push_nat0(bl.candidates_evaluated);
        bw.push_nat0(bl.vm_ticks_spent);
        bw.push_nat0(bl.lean_checks_run);
        bw.push_nat0(bl.mdl_active_before);
        bw.push_nat0(bl.mdl_active_after);
    }

    bw.push_nat0(s.negative_transfers.size());
    for (const auto& nt : s.negative_transfers) {
        bw.push_string(nt.event_id);
        bw.push_nat0(nt.epoch);
        bw.push_string(nt.candidate_id);
        bw.push_string(nt.probe_id);
        bw.push_int64(nt.expected_value);
        bw.push_int64(nt.observed_value);
        bw.push_nat0(nt.ticks_before);
        bw.push_nat0(nt.ticks_after);
        bw.push_string(nt.action_taken);
    }

    bw.push_nat0(s.cross_domain_merges.size());
    for (const auto& m : s.cross_domain_merges) {
        bw.push_nat0(m.parent_schema_id);
        bw.push_nat0(m.parent_a_id);
        bw.push_nat0(m.parent_b_id);
        bw.push_string(m.unified_ast_sha256);
        bw.push_nat0(m.num_holes);
        bw.push_nat0(m.type_var_count);
        bw.push_string(m.lean_theorem);
    }

    bw.push_nat0(s.transfer_bindings.size());
    for (const auto& tb : s.transfer_bindings) {
        bw.push_nat0(tb.schema_id);
        bw.push_nat0(tb.target_organ_id);
        bw.push_string(tb.target_carrier);
        bw.push_u64_exact(tb.target_modulus);
        bw.push_nat0(tb.adapter_bits);
        bw.push_nat0(tb.adapter_ticks);
        bw.push_string(tb.mode_name);
        bw.push_bool(tb.verified);
    }
}

inline SystemState decode_system_state(BitReader& br) {
    SystemState s;
    s.schema_version = static_cast<uint32_t>(br.read_nat0());
    s.dsl_tier = static_cast<DslTier>(br.read_uint(2u));
    s.epoch = static_cast<uint32_t>(br.read_nat0());
    s.stage_name = br.read_string();
    s.constitution_sha256 = br.read_string();

    uint64_t no = br.read_nat0();
    s.organs.resize(static_cast<size_t>(no));
    for (uint64_t i = 0u; i < no; ++i) s.organs[static_cast<size_t>(i)] = decode_organ_payload(br);

    uint64_t nsi = br.read_nat0();
    s.status_index.resize(static_cast<size_t>(nsi));
    for (uint64_t i = 0u; i < nsi; ++i) {
        StatusEntry se;
        se.organ_id = static_cast<uint32_t>(br.read_nat0());
        se.mut_stage = static_cast<MutStage>(br.read_uint(2u));
        se.knowledge = static_cast<KnowledgeStatus>(br.read_uint(3u));
        se.active_flag = static_cast<uint8_t>(br.read_uint(2u));
        se.updated_epoch = static_cast<uint32_t>(br.read_nat0());
        s.status_index[static_cast<size_t>(i)] = se;
    }

    uint64_t nrt = br.read_nat0();
    s.routing_table.resize(static_cast<size_t>(nrt));
    for (uint64_t i = 0u; i < nrt; ++i) {
        RoutingEntry re;
        re.task_id = static_cast<uint32_t>(br.read_nat0());
        re.organ_id = static_cast<int32_t>(br.read_int64());
        re.updated_epoch = static_cast<uint32_t>(br.read_nat0());
        s.routing_table[static_cast<size_t>(i)] = re;
    }

    uint64_t nle = br.read_nat0();
    s.lineage.resize(static_cast<size_t>(nle));
    for (uint64_t i = 0u; i < nle; ++i) {
        LineageEdge le;
        le.seq_no = static_cast<uint32_t>(br.read_nat0());
        le.event_id = br.read_string();
        le.parent_organ_id = static_cast<int32_t>(br.read_int64());
        le.child_organ_id = static_cast<int32_t>(br.read_int64());
        le.relation = br.read_string();
        le.epoch = static_cast<uint32_t>(br.read_nat0());
        s.lineage[static_cast<size_t>(i)] = le;
    }

    uint64_t nl = br.read_nat0();
    s.laws.resize(static_cast<size_t>(nl));
    for (uint64_t i = 0u; i < nl; ++i) s.laws[static_cast<size_t>(i)] = decode_law(br);

    uint64_t na = br.read_nat0();
    s.algebras.resize(static_cast<size_t>(na));
    for (uint64_t i = 0u; i < na; ++i) {
        AlgebraRecord a;
        a.id = static_cast<uint32_t>(br.read_nat0());
        a.name = br.read_string();
        a.carrier_name = br.read_string();
        a.modulus = br.read_u64_exact();
        uint64_t nx = br.read_nat0();
        a.axioms.resize(static_cast<size_t>(nx));
        for (uint64_t j = 0u; j < nx; ++j) a.axioms[static_cast<size_t>(j)] = br.read_string();
        a.verified_in_lean = br.read_bool();
        a.lean_theorem = br.read_string();
        uint64_t ns = br.read_nat0();
        a.source_organs.resize(static_cast<size_t>(ns));
        for (uint64_t j = 0u; j < ns; ++j) a.source_organs[static_cast<size_t>(j)] = static_cast<uint32_t>(br.read_nat0());
        s.algebras[static_cast<size_t>(i)] = a;
    }

    uint64_t nq = br.read_nat0();
    s.quotients.resize(static_cast<size_t>(nq));
    for (uint64_t i = 0u; i < nq; ++i) {
        QuotientRecord q;
        q.id = static_cast<uint32_t>(br.read_nat0());
        q.name = br.read_string();
        q.projection_desc = br.read_string();
        q.induced_dynamics_desc = br.read_string();
        q.observable_desc = br.read_string();
        q.non_trivial = br.read_bool();
        q.surjective = br.read_bool();
        uint64_t ncl = br.read_nat0();
        q.cert_labels.resize(static_cast<size_t>(ncl));
        for (uint64_t j = 0u; j < ncl; ++j) q.cert_labels[static_cast<size_t>(j)] = br.read_string();
        q.bound_organ_id = static_cast<uint32_t>(br.read_nat0());
        q.full_dynamics_organ_id = static_cast<uint32_t>(br.read_nat0());
        q.projection_organ_id = static_cast<uint32_t>(br.read_nat0());
        q.quotient_dynamics_organ_id = static_cast<uint32_t>(br.read_nat0());
        q.lean_theorem = br.read_string();
        s.quotients[static_cast<size_t>(i)] = q;
    }

    uint64_t nc = br.read_nat0();
    s.certs.resize(static_cast<size_t>(nc));
    for (uint64_t i = 0u; i < nc; ++i) {
        FourCertRecord c;
        c.organ_id = static_cast<uint32_t>(br.read_nat0());
        c.target_ast_sha256 = br.read_string();
        c.semantic = static_cast<CertGrade>(br.read_uint(2u));
        c.safety = static_cast<CertGrade>(br.read_uint(2u));
        c.termination = static_cast<CertGrade>(br.read_uint(2u));
        c.resource = static_cast<CertGrade>(br.read_uint(2u));
        c.lean_theorem = br.read_string();
        c.max_nodes_checked = br.read_nat0();
        c.max_ticks_bound = br.read_nat0();
        uint64_t nmt = br.read_nat0();
        c.multiset_tags.resize(static_cast<size_t>(nmt));
        for (uint64_t j = 0u; j < nmt; ++j) c.multiset_tags[static_cast<size_t>(j)] = br.read_string();
        c.spec_kind = static_cast<CertSpecKind>(br.read_uint(5u));
        c.domain_guard = br.read_string();
        c.cert_id = br.read_string();
        c.evidence_level = static_cast<EvidenceLevel>(br.read_uint(2u));
        c.issued_epoch = static_cast<uint32_t>(br.read_nat0());
        c.lean_verified = br.read_bool();
        c.cpp_diff_verified = br.read_bool();
        c.referee_receipt_sha256 = br.read_string();
        s.certs[static_cast<size_t>(i)] = c;
    }

    uint64_t nce = br.read_nat0();
    s.counterexamples.resize(static_cast<size_t>(nce));
    for (uint64_t i = 0u; i < nce; ++i) {
        CounterexampleRecord ce;
        ce.id = static_cast<uint32_t>(br.read_nat0());
        ce.law_or_organ_id = static_cast<uint32_t>(br.read_nat0());
        ce.description = br.read_string();
        uint64_t nw = br.read_nat0();
        ce.witness_inputs.resize(static_cast<size_t>(nw));
        for (uint64_t j = 0u; j < nw; ++j) ce.witness_inputs[static_cast<size_t>(j)] = br.read_int64();
        ce.expected_str = br.read_string();
        ce.observed_str = br.read_string();
        ce.resolved = br.read_bool();
        s.counterexamples[static_cast<size_t>(i)] = ce;
    }

    uint64_t npr = br.read_nat0();
    s.provenance.resize(static_cast<size_t>(npr));
    for (uint64_t i = 0u; i < npr; ++i) {
        ProvenanceRecord pr;
        pr.seq_no = static_cast<uint32_t>(br.read_nat0());
        pr.artifact_kind = br.read_string();
        pr.artifact_id = static_cast<uint32_t>(br.read_nat0());
        pr.origin = br.read_string();
        pr.evidence_sha256 = br.read_string();
        pr.source_event_id = br.read_string();
        uint64_t npa = br.read_nat0();
        pr.parent_artifact_ids.resize(static_cast<size_t>(npa));
        for (uint64_t j = 0u; j < npa; ++j) pr.parent_artifact_ids[static_cast<size_t>(j)] = static_cast<uint32_t>(br.read_nat0());
        s.provenance[static_cast<size_t>(i)] = pr;
    }

    s.rng_state.seed = br.read_u64_exact();
    s.rng_state.s0 = br.read_u64_exact();
    s.rng_state.s1 = br.read_u64_exact();
    s.rng_state.draws = br.read_nat0();

    s.search_state.frontier_size = static_cast<uint32_t>(br.read_nat0());
    s.search_state.hypotheses_tested = static_cast<uint32_t>(br.read_nat0());
    s.search_state.active_max_nodes = static_cast<uint32_t>(br.read_nat0());
    s.search_state.active_lambda = static_cast<uint32_t>(br.read_nat0());
    uint64_t nfi = br.read_nat0();
    s.search_state.frontier_items.resize(static_cast<size_t>(nfi));
    for (uint64_t i = 0u; i < nfi; ++i) s.search_state.frontier_items[static_cast<size_t>(i)] = br.read_string();

    s.learner_state = decode_learner_state(br);

    uint64_t nbl = br.read_nat0();
    s.budget_ledger.resize(static_cast<size_t>(nbl));
    for (uint64_t i = 0u; i < nbl; ++i) {
        BudgetLedgerEntry bl;
        bl.seq_no = static_cast<uint32_t>(br.read_nat0());
        bl.event_id = br.read_string();
        bl.epoch = static_cast<uint32_t>(br.read_nat0());
        bl.stage_name = br.read_string();
        bl.candidates_evaluated = br.read_nat0();
        bl.vm_ticks_spent = br.read_nat0();
        bl.lean_checks_run = static_cast<uint32_t>(br.read_nat0());
        bl.mdl_active_before = br.read_nat0();
        bl.mdl_active_after = br.read_nat0();
        s.budget_ledger[static_cast<size_t>(i)] = bl;
    }

    uint64_t nnt = br.read_nat0();
    s.negative_transfers.resize(static_cast<size_t>(nnt));
    for (uint64_t i = 0u; i < nnt; ++i) {
        NegativeTransferEntry nt;
        nt.event_id = br.read_string();
        nt.epoch = static_cast<uint32_t>(br.read_nat0());
        nt.candidate_id = br.read_string();
        nt.probe_id = br.read_string();
        nt.expected_value = br.read_int64();
        nt.observed_value = br.read_int64();
        nt.ticks_before = br.read_nat0();
        nt.ticks_after = br.read_nat0();
        nt.action_taken = br.read_string();
        s.negative_transfers[static_cast<size_t>(i)] = nt;
    }

    uint64_t ncm = br.read_nat0();
    s.cross_domain_merges.resize(static_cast<size_t>(ncm));
    for (uint64_t i = 0u; i < ncm; ++i) {
        CrossDomainMergeRecord m;
        m.parent_schema_id = static_cast<uint32_t>(br.read_nat0());
        m.parent_a_id = static_cast<uint32_t>(br.read_nat0());
        m.parent_b_id = static_cast<uint32_t>(br.read_nat0());
        m.unified_ast_sha256 = br.read_string();
        m.num_holes = static_cast<uint32_t>(br.read_nat0());
        m.type_var_count = static_cast<uint32_t>(br.read_nat0());
        m.lean_theorem = br.read_string();
        s.cross_domain_merges[static_cast<size_t>(i)] = m;
    }

    uint64_t ntb = br.read_nat0();
    s.transfer_bindings.resize(static_cast<size_t>(ntb));
    for (uint64_t i = 0u; i < ntb; ++i) {
        TransferBindingRecord tb;
        tb.schema_id = static_cast<uint32_t>(br.read_nat0());
        tb.target_organ_id = static_cast<uint32_t>(br.read_nat0());
        tb.target_carrier = br.read_string();
        tb.target_modulus = br.read_u64_exact();
        tb.adapter_bits = br.read_nat0();
        tb.adapter_ticks = br.read_nat0();
        tb.mode_name = br.read_string();
        tb.verified = br.read_bool();
        s.transfer_bindings[static_cast<size_t>(i)] = tb;
    }
    return s;
}

inline std::vector<uint8_t> pack_kraft_bits(const std::vector<uint8_t>& bits) {
    uint64_t nbits = bits.size();
    size_t nbytes = 8u + static_cast<size_t>((nbits + 7u) / 8u);
    std::vector<uint8_t> out(nbytes, 0u);
    for (int i = 0; i < 8; ++i) out[static_cast<size_t>(i)] = static_cast<uint8_t>((nbits >> (i * 8)) & 0xFFu);
    for (size_t i = 0u; i < bits.size(); ++i) {
        if (bits[i] & 1u) out[8u + (i >> 3)] |= static_cast<uint8_t>(1u << (7u - (i & 7u)));
    }
    return out;
}

inline std::vector<uint8_t> unpack_kraft_bits(const std::vector<uint8_t>& packed) {
    if (packed.size() < 8u) throw std::runtime_error("Corrupt kraft container (< 8B)");
    uint64_t nbits = 0u;
    for (int i = 0; i < 8; ++i) nbits |= (static_cast<uint64_t>(packed[static_cast<size_t>(i)]) << (i * 8));
    if (packed.size() < 8u + static_cast<size_t>((nbits + 7u) / 8u)) {
        throw std::runtime_error("Truncated kraft bitstream");
    }
    std::vector<uint8_t> bits(static_cast<size_t>(nbits), 0u);
    for (uint64_t i = 0u; i < nbits; ++i) {
        uint8_t byte_v = packed[8u + static_cast<size_t>(i >> 3)];
        bits[static_cast<size_t>(i)] = static_cast<uint8_t>((byte_v >> (7u - (i & 7u))) & 1u);
    }
    return bits;
}

struct MdlBreakdown {
    uint64_t l_constitution_bits{0};
    uint64_t l_active_bits{0};
    uint64_t l_archive_bits{0};
    uint64_t l_total_bits{0};
    uint64_t l_learner_bits{0};
    bool kraft_roundtrip_ok{false};
    bool prefix_free_canary_ok{false};
};

inline uint64_t compute_constitution_bits(const std::filesystem::path& constitution_dir) {
    uint64_t total_bytes = 0u;
    if (std::filesystem::exists(constitution_dir)) {
        for (const auto& entry : std::filesystem::directory_iterator(constitution_dir)) {
            if (!entry.is_regular_file()) continue;
            std::string ext = entry.path().extension().string();
            if (ext == ".lean" || ext == ".json") {
                total_bytes += static_cast<uint64_t>(entry.file_size());
            }
        }
    }
    return total_bytes * 8u;
}

inline MdlBreakdown compute_mdl_and_verify_kraft(const SystemState& s, uint64_t constitution_bits) {
    MdlBreakdown res;
    res.l_constitution_bits = constitution_bits;

    BitWriter bw, lrbw;
    encode_system_state(bw, s);
    encode_learner_state(lrbw, s.learner_state);
    uint64_t state_bits = bw.bits.size();
    res.l_total_bits = state_bits;
    res.l_learner_bits = lrbw.bits.size();

    uint64_t archive_bits = 0u;
    for (const auto& o : s.organs) {
        if (o.mut_stage == MutStage::Superseded ||
            o.knowledge == KnowledgeStatus::SupersededKeepHistory ||
            o.knowledge == KnowledgeStatus::Refuted) {
            BitWriter obw;
            encode_organ_payload(obw, o);
            archive_bits += obw.bits.size();
        }
    }
    res.l_archive_bits = archive_bits;
    res.l_active_bits = (state_bits >= archive_bits) ? (state_bits - archive_bits) : state_bits;

    try {
        BitReader br1(bw.bits);
        SystemState dec = decode_system_state(br1);
        res.kraft_roundtrip_ok = (dec == s && br1.pos == bw.bits.size());

        BitWriter bw_can = bw;
        constexpr uint64_t kCanary = 0x1A5A5A5A5ULL;
        bw_can.push_uint(kCanary, 37u);
        BitReader br2(bw_can.bits);
        SystemState dec2 = decode_system_state(br2);
        uint64_t tail = br2.read_uint(37u);
        res.prefix_free_canary_ok = (dec2 == s && tail == kCanary && br2.pos == bw_can.bits.size());
    } catch (...) {
        res.kraft_roundtrip_ok = false;
        res.prefix_free_canary_ok = false;
    }
    return res;
}

} // namespace fn_shared

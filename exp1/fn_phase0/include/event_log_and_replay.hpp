#pragma once

#include "fn_page_store.hpp"
#include "trusted_proof_authority.hpp"

#include <cctype>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace fn_exp {

enum class EvolutionEventType : uint8_t {
    HypothesisCreated     = 0,
    CounterexampleFound   = 1,
    QuotientCreated       = 2,
    ClosureDiscovered     = 3,
    OperatorSynthesized   = 4,
    ProofAccepted         = 5,
    OrganCommitted        = 6,
    StructureRejected     = 7,
    StructureSuperseded   = 8,
    LearningPolicyChanged = 9,
};

inline const char* event_type_name(EvolutionEventType t) noexcept {
    switch (t) {
        case EvolutionEventType::HypothesisCreated: return "HypothesisCreated";
        case EvolutionEventType::CounterexampleFound: return "CounterexampleFound";
        case EvolutionEventType::QuotientCreated: return "QuotientCreated";
        case EvolutionEventType::ClosureDiscovered: return "ClosureDiscovered";
        case EvolutionEventType::OperatorSynthesized: return "OperatorSynthesized";
        case EvolutionEventType::ProofAccepted: return "ProofAccepted";
        case EvolutionEventType::OrganCommitted: return "OrganCommitted";
        case EvolutionEventType::StructureRejected: return "StructureRejected";
        case EvolutionEventType::StructureSuperseded: return "StructureSuperseded";
        case EvolutionEventType::LearningPolicyChanged: return "LearningPolicyChanged";
    }
    return "Unknown";
}

struct EvolutionEvent {
    uint32_t           seq_no{0};
    std::string        event_id;
    EvolutionEventType type{EvolutionEventType::HypothesisCreated};
    uint32_t           epoch{0};
    std::string        stage_name;
    std::string        description;
    std::string        prev_state_sha256;
    std::string        post_state_sha256;

    OrganPayload          payload_organ{};
    ProofCertRecord       payload_cert{};
    LearnedLaw            payload_law{};
    AlgebraicObjectRecord payload_algebra{};
    QuotientSpaceRecord   payload_quotient{};
    CounterexampleRecord  payload_counterexample{};
    ProvenanceRecord      payload_provenance{};
    int32_t               target_organ_id{-1};
    int32_t               replacement_organ_id{-1};
    uint32_t              target_task_idx{0};
    std::string           target_task_name;
    LearnerMechanismState payload_learner{};
    bool                  has_route_update{false};

    bool                  has_rng_update{false};
    uint64_t              rng_state_after{0};
    bool                  has_budget_entry{false};
    BudgetLedgerEntry     payload_budget_entry{};
    bool                  has_neg_transfer{false};
    NegativeTransferEntry payload_neg_transfer{};
};

inline std::string bytes_to_hex(const std::vector<uint8_t>& bytes) {
    static constexpr char kHex[] = "0123456789abcdef";
    std::string out;
    out.reserve(bytes.size() * 2);
    for (uint8_t b : bytes) {
        out.push_back(kHex[(b >> 4) & 0x0F]);
        out.push_back(kHex[b & 0x0F]);
    }
    return out;
}

inline std::vector<uint8_t> hex_to_bytes(const std::string& hex) {
    if (hex.size() % 2 != 0) throw std::runtime_error("Odd hex length");
    std::vector<uint8_t> out(hex.size() / 2, 0u);
    auto nibble = [](char c) -> uint8_t {
        if (c >= '0' && c <= '9') return static_cast<uint8_t>(c - '0');
        if (c >= 'a' && c <= 'f') return static_cast<uint8_t>(10 + (c - 'a'));
        if (c >= 'A' && c <= 'F') return static_cast<uint8_t>(10 + (c - 'A'));
        throw std::runtime_error("Invalid hex char");
    };
    for (size_t i = 0; i < out.size(); ++i) {
        out[i] = static_cast<uint8_t>((nibble(hex[i * 2]) << 4) | nibble(hex[i * 2 + 1]));
    }
    return out;
}

inline void encode_evolution_event(BitWriter& w, const EvolutionEvent& ev) {
    w.write_nat0(ev.seq_no);
    w.write_string(ev.event_id);
    w.write_uint(static_cast<uint64_t>(ev.type) & 0x0Fu, 4);
    w.write_nat0(ev.epoch);
    w.write_string(ev.stage_name);
    w.write_string(ev.description);
    w.write_string(ev.prev_state_sha256);
    w.write_string(ev.post_state_sha256);

    w.write_nat0(ev.payload_organ.id);
    w.write_string(ev.payload_organ.name);
    encode_ast_program(w, ev.payload_organ.ast);
    w.write_nat0(ev.payload_organ.birth_epoch);
    w.write_string(ev.payload_organ.birth_stage);
    w.write_string(ev.payload_organ.birth_event_id);
    w.write_string(ev.payload_organ.origin);
    w.write_string(ev.payload_organ.ast_sha256);
    w.write_string(ev.payload_organ.payload_sha256);
    w.write_u64(ev.payload_organ.code_bits);

    w.write_string(ev.payload_cert.cert_id);
    w.write_string(ev.payload_cert.subject_type);
    w.write_nat0(ev.payload_cert.subject_id);
    w.write_string(ev.payload_cert.ast_sha256);
    w.write_uint(ev.payload_cert.semantic_cert ? 1u : 0u, 1);
    w.write_uint(ev.payload_cert.safety_cert ? 1u : 0u, 1);
    w.write_uint(ev.payload_cert.termination_cert ? 1u : 0u, 1);
    w.write_uint(ev.payload_cert.resource_cert ? 1u : 0u, 1);
    w.write_u64(ev.payload_cert.resource_tick_bound);
    w.write_string(ev.payload_cert.domain_guard);
    w.write_string(ev.payload_cert.lean_theorem);
    w.write_uint(ev.payload_cert.lean_verified ? 1u : 0u, 1);
    w.write_uint(ev.payload_cert.cpp_diff_verified ? 1u : 0u, 1);
    w.write_nat0(ev.payload_cert.issued_epoch);
    w.write_string(ev.payload_cert.cert_sha256);

    w.write_nat0(ev.payload_law.id);
    w.write_string(ev.payload_law.name);
    w.write_uint(ev.payload_law.active ? 1u : 0u, 1);
    w.write_uint(ev.payload_law.num_holes & 0x0Fu, 4);
    encode_ast_program(w, ev.payload_law.guard_ast);
    encode_ast_program(w, ev.payload_law.pattern_ast);
    encode_ast_program(w, ev.payload_law.replacement_ast);
    w.write_nat0(ev.payload_law.birth_epoch);
    w.write_string(ev.payload_law.birth_event_id);
    w.write_string(ev.payload_law.origin);
    w.write_string(ev.payload_law.lean_theorem);
    w.write_u64(ev.payload_law.code_bits);

    w.write_string(ev.payload_algebra.id);
    w.write_string(ev.payload_algebra.kind);
    w.write_nat0(ev.payload_algebra.dimension);
    w.write_nat0(ev.payload_algebra.mul_ops_per_step);
    w.write_string(ev.payload_algebra.status);
    w.write_string(ev.payload_algebra.domain_guard);
    w.write_string(ev.payload_algebra.discovered_at_event);
    w.write_string(ev.payload_algebra.notes);

    w.write_string(ev.payload_quotient.id);
    w.write_string(ev.payload_quotient.equivalence_relation);
    w.write_string(ev.payload_quotient.quotient_space);
    w.write_nat0(ev.payload_quotient.num_classes);
    w.write_string(ev.payload_quotient.discovered_at_event);

    w.write_string(ev.payload_counterexample.event_id);
    w.write_string(ev.payload_counterexample.target_id);
    w.write_string(ev.payload_counterexample.predicate_tested);
    w.write_string(ev.payload_counterexample.witness_inputs);
    w.write_string(ev.payload_counterexample.reason);

    w.write_string(ev.payload_provenance.artifact_kind);
    w.write_nat0(ev.payload_provenance.artifact_id);
    w.write_string(ev.payload_provenance.origin);
    w.write_string(ev.payload_provenance.source_event_id);
    w.write_string(ev.payload_provenance.parent_refs);

    w.write_signed_int(ev.target_organ_id);
    w.write_signed_int(ev.replacement_organ_id);
    w.write_nat0(ev.target_task_idx);
    w.write_string(ev.target_task_name);
    encode_learner_state(w, ev.payload_learner);
    w.write_uint(ev.has_route_update ? 1u : 0u, 1);

    w.write_uint(ev.has_rng_update ? 1u : 0u, 1);
    w.write_u64(ev.rng_state_after);
    w.write_uint(ev.has_budget_entry ? 1u : 0u, 1);
    w.write_nat0(ev.payload_budget_entry.seq_no);
    w.write_string(ev.payload_budget_entry.event_id);
    w.write_nat0(ev.payload_budget_entry.epoch);
    w.write_string(ev.payload_budget_entry.stage_name);
    w.write_u64(ev.payload_budget_entry.candidates_evaluated);
    w.write_u64(ev.payload_budget_entry.vm_ticks_spent);
    w.write_nat0(ev.payload_budget_entry.lean_checks_run);
    w.write_u64(ev.payload_budget_entry.mdl_active_before);
    w.write_u64(ev.payload_budget_entry.mdl_active_after);

    w.write_uint(ev.has_neg_transfer ? 1u : 0u, 1);
    w.write_string(ev.payload_neg_transfer.event_id);
    w.write_nat0(ev.payload_neg_transfer.epoch);
    w.write_string(ev.payload_neg_transfer.candidate_id);
    w.write_string(ev.payload_neg_transfer.probe_id);
    w.write_signed_int(ev.payload_neg_transfer.expected_value);
    w.write_signed_int(ev.payload_neg_transfer.observed_value);
    w.write_u64(ev.payload_neg_transfer.ticks_before);
    w.write_u64(ev.payload_neg_transfer.ticks_after);
    w.write_string(ev.payload_neg_transfer.action_taken);
}

inline EvolutionEvent decode_evolution_event(BitReader& r) {
    EvolutionEvent ev;
    ev.seq_no = static_cast<uint32_t>(r.read_nat0());
    ev.event_id = r.read_string();
    ev.type = static_cast<EvolutionEventType>(r.read_uint(4));
    ev.epoch = static_cast<uint32_t>(r.read_nat0());
    ev.stage_name = r.read_string();
    ev.description = r.read_string();
    ev.prev_state_sha256 = r.read_string();
    ev.post_state_sha256 = r.read_string();

    ev.payload_organ.id = static_cast<uint32_t>(r.read_nat0());
    ev.payload_organ.name = r.read_string();
    ev.payload_organ.ast = decode_ast_program(r);
    ev.payload_organ.birth_epoch = static_cast<uint32_t>(r.read_nat0());
    ev.payload_organ.birth_stage = r.read_string();
    ev.payload_organ.birth_event_id = r.read_string();
    ev.payload_organ.origin = r.read_string();
    ev.payload_organ.ast_sha256 = r.read_string();
    ev.payload_organ.payload_sha256 = r.read_string();
    ev.payload_organ.code_bits = r.read_u64();

    ev.payload_cert.cert_id = r.read_string();
    ev.payload_cert.subject_type = r.read_string();
    ev.payload_cert.subject_id = static_cast<uint32_t>(r.read_nat0());
    ev.payload_cert.ast_sha256 = r.read_string();
    ev.payload_cert.semantic_cert = (r.read_uint(1) == 1u);
    ev.payload_cert.safety_cert = (r.read_uint(1) == 1u);
    ev.payload_cert.termination_cert = (r.read_uint(1) == 1u);
    ev.payload_cert.resource_cert = (r.read_uint(1) == 1u);
    ev.payload_cert.resource_tick_bound = r.read_u64();
    ev.payload_cert.domain_guard = r.read_string();
    ev.payload_cert.lean_theorem = r.read_string();
    ev.payload_cert.lean_verified = (r.read_uint(1) == 1u);
    ev.payload_cert.cpp_diff_verified = (r.read_uint(1) == 1u);
    ev.payload_cert.issued_epoch = static_cast<uint32_t>(r.read_nat0());
    ev.payload_cert.cert_sha256 = r.read_string();

    ev.payload_law.id = static_cast<uint32_t>(r.read_nat0());
    ev.payload_law.name = r.read_string();
    ev.payload_law.active = (r.read_uint(1) == 1u);
    ev.payload_law.num_holes = static_cast<uint8_t>(r.read_uint(4));
    ev.payload_law.guard_ast = decode_ast_program(r);
    ev.payload_law.pattern_ast = decode_ast_program(r);
    ev.payload_law.replacement_ast = decode_ast_program(r);
    ev.payload_law.birth_epoch = static_cast<uint32_t>(r.read_nat0());
    ev.payload_law.birth_event_id = r.read_string();
    ev.payload_law.origin = r.read_string();
    ev.payload_law.lean_theorem = r.read_string();
    ev.payload_law.code_bits = r.read_u64();

    ev.payload_algebra.id = r.read_string();
    ev.payload_algebra.kind = r.read_string();
    ev.payload_algebra.dimension = static_cast<uint32_t>(r.read_nat0());
    ev.payload_algebra.mul_ops_per_step = static_cast<uint32_t>(r.read_nat0());
    ev.payload_algebra.status = r.read_string();
    ev.payload_algebra.domain_guard = r.read_string();
    ev.payload_algebra.discovered_at_event = r.read_string();
    ev.payload_algebra.notes = r.read_string();

    ev.payload_quotient.id = r.read_string();
    ev.payload_quotient.equivalence_relation = r.read_string();
    ev.payload_quotient.quotient_space = r.read_string();
    ev.payload_quotient.num_classes = static_cast<uint32_t>(r.read_nat0());
    ev.payload_quotient.discovered_at_event = r.read_string();

    ev.payload_counterexample.event_id = r.read_string();
    ev.payload_counterexample.target_id = r.read_string();
    ev.payload_counterexample.predicate_tested = r.read_string();
    ev.payload_counterexample.witness_inputs = r.read_string();
    ev.payload_counterexample.reason = r.read_string();

    ev.payload_provenance.artifact_kind = r.read_string();
    ev.payload_provenance.artifact_id = static_cast<uint32_t>(r.read_nat0());
    ev.payload_provenance.origin = r.read_string();
    ev.payload_provenance.source_event_id = r.read_string();
    ev.payload_provenance.parent_refs = r.read_string();

    ev.target_organ_id = static_cast<int32_t>(r.read_signed_int());
    ev.replacement_organ_id = static_cast<int32_t>(r.read_signed_int());
    ev.target_task_idx = static_cast<uint32_t>(r.read_nat0());
    ev.target_task_name = r.read_string();
    ev.payload_learner = decode_learner_state(r);
    ev.has_route_update = (r.read_uint(1) == 1u);

    ev.has_rng_update = (r.read_uint(1) == 1u);
    ev.rng_state_after = r.read_u64();
    ev.has_budget_entry = (r.read_uint(1) == 1u);
    ev.payload_budget_entry.seq_no = static_cast<uint32_t>(r.read_nat0());
    ev.payload_budget_entry.event_id = r.read_string();
    ev.payload_budget_entry.epoch = static_cast<uint32_t>(r.read_nat0());
    ev.payload_budget_entry.stage_name = r.read_string();
    ev.payload_budget_entry.candidates_evaluated = r.read_u64();
    ev.payload_budget_entry.vm_ticks_spent = r.read_u64();
    ev.payload_budget_entry.lean_checks_run = static_cast<uint32_t>(r.read_nat0());
    ev.payload_budget_entry.mdl_active_before = r.read_u64();
    ev.payload_budget_entry.mdl_active_after = r.read_u64();

    ev.has_neg_transfer = (r.read_uint(1) == 1u);
    ev.payload_neg_transfer.event_id = r.read_string();
    ev.payload_neg_transfer.epoch = static_cast<uint32_t>(r.read_nat0());
    ev.payload_neg_transfer.candidate_id = r.read_string();
    ev.payload_neg_transfer.probe_id = r.read_string();
    ev.payload_neg_transfer.expected_value = r.read_signed_int();
    ev.payload_neg_transfer.observed_value = r.read_signed_int();
    ev.payload_neg_transfer.ticks_before = r.read_u64();
    ev.payload_neg_transfer.ticks_after = r.read_u64();
    ev.payload_neg_transfer.action_taken = r.read_string();
    return ev;
}

inline std::string compute_state_canonical_sha256(const OrganomeState& st) {
    BitWriter bw;
    encode_full_organome(bw, st);
    auto packed = FnCowPageStore::pack_bits(bw.bits());
    return sha256_bytes(packed.data(), packed.size());
}

inline void apply_evolution_event(
    OrganomeState& st,
    const EvolutionEvent& ev,
    const TrustedProofRegistry& trusted_registry) {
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

    // Trusted Proof-Gate validation BEFORE mutating state (strong exception safety!)
    switch (ev.type) {
        case EvolutionEventType::OperatorSynthesized:
        case EvolutionEventType::OrganCommitted: {
            // Unverified synthesized/committed candidates MUST enter as CandidateQuarantined and NEVER route directly!
            if (ev.has_route_update) {
                throw std::runtime_error(
                    "ProofGateViolation: unverified organ cannot enter active routing_table before ProofAccepted");
            }
            break;
        }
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
            if (pc.ast_sha256 != target_org->ast_sha256) {
                throw std::runtime_error("ProofGateViolation: ProofAccepted ast_sha256 mismatch against stored organ");
            }
            if (!pc.semantic_cert || !pc.safety_cert || !pc.termination_cert ||
                !pc.resource_cert || !pc.lean_verified || !pc.cpp_diff_verified) {
                throw std::runtime_error("ProofGateViolation: ProofAccepted missing required verified obligations");
            }
            if (pc.lean_theorem.empty() || pc.lean_theorem == "none" || pc.domain_guard.empty() || pc.domain_guard == "none") {
                throw std::runtime_error("ProofGateViolation: ProofAccepted missing domain_guard or lean_theorem binding");
            }
            if (pc.cert_sha256.empty()) {
                throw std::runtime_error("ProofGateViolation: empty cert_sha256 receipt rejected");
            }
            if (!trusted_registry.is_certified(pc, target_org->ast_sha256)) {
                throw std::runtime_error(
                    "ProofGateViolation: unissued, self-signed, tampered, or forged ProofCertRecord rejected by TrustedProofRegistry");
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
                    "ProofGateViolation: cannot supersede onto unverified CandidateQuarantined or KnockedOut replacement");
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
                            "ProofGateViolation: StructureSuperseded replacement domain/spec is narrower or incompatible with superseded organ");
                    }
                }
            }
            size_t matched_routes = 0;
            for (const auto& rt : st.routing_table) {
                if (rt.task_idx == ev.target_task_idx) {
                    ++matched_routes;
                    if (!ev.target_task_name.empty() && ev.target_task_name != rt.task_name) {
                        throw std::runtime_error("ProofGateViolation: StructureSuperseded target_task_name mismatch against routing_table");
                    }
                    std::string route_err;
                    if (!trusted_registry.check_route_coverage(*rep_cert, rt.task_idx, rt.task_name, route_err)) {
                        throw std::runtime_error("ProofGateViolation: " + route_err);
                    }
                }
            }
            if (matched_routes == 0) {
                throw std::runtime_error(
                    "ProofGateViolation: StructureSuperseded targets unregistered or unrouted task_idx=" +
                    std::to_string(ev.target_task_idx));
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

            // Enter strictly as CandidateQuarantined until ProofAccepted verifies it!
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

inline std::vector<EvolutionEvent> load_events_from_jsonl_disk(const std::filesystem::path& jsonl_path) {
    std::ifstream ifs(jsonl_path, std::ios::binary);
    if (!ifs) throw std::runtime_error("Cannot open event_stream.jsonl: " + jsonl_path.string());
    std::vector<EvolutionEvent> events;
    std::string line;
    while (std::getline(ifs, line)) {
        if (line.empty()) continue;
        const std::string key = "\"payload_kraft_hex\": \"";
        auto pos = line.find(key);
        if (pos == std::string::npos) {
            throw std::runtime_error("Missing payload_kraft_hex in disk event_stream.jsonl");
        }
        size_t start = pos + key.size();
        size_t end = line.find('"', start);
        if (end == std::string::npos) throw std::runtime_error("Malformed payload_kraft_hex JSON");
        std::string hex = line.substr(start, end - start);
        auto packed = hex_to_bytes(hex);
        auto bits = FnCowPageStore::unpack_bits(packed);
        BitReader br(bits);
        EvolutionEvent ev = decode_evolution_event(br);
        if (!br.at_end()) throw std::runtime_error("Trailing bits in decoded EvolutionEvent");
        events.push_back(std::move(ev));
    }
    return events;
}

inline std::vector<EvolutionEvent> load_events_from_kraft_bin_disk(const std::filesystem::path& bin_path) {
    std::ifstream ifs(bin_path, std::ios::binary | std::ios::ate);
    if (!ifs) throw std::runtime_error("Cannot open event_stream.kraft.bin: " + bin_path.string());
    std::streamsize sz = ifs.tellg();
    ifs.seekg(0, std::ios::beg);
    std::vector<uint8_t> packed(static_cast<size_t>(std::max<std::streamsize>(0, sz)));
    if (sz > 0) ifs.read(reinterpret_cast<char*>(packed.data()), sz);
    auto bits = FnCowPageStore::unpack_bits(packed);
    BitReader br(bits);
    uint64_t n = br.read_nat0();
    std::vector<EvolutionEvent> out;
    out.reserve(static_cast<size_t>(n));
    for (uint64_t i = 0; i < n; ++i) out.push_back(decode_evolution_event(br));
    if (!br.at_end()) throw std::runtime_error("Trailing bits in event_stream.kraft.bin");
    return out;
}

struct EventReplayCheck {
    uint32_t    seq_no{0};
    std::string event_id;
    std::string type_name;
    bool        prev_hash_match{false};
    bool        post_hash_match{false};
    bool        kraft_ok{false};
    std::string actual_post_sha256;
};

inline std::vector<EventReplayCheck> verify_event_chain_replay(
    const OrganomeState& initial_s00,
    const std::vector<EvolutionEvent>& events,
    const TrustedProofRegistry& trusted_registry,
    OrganomeState* final_state_out = nullptr) {
    OrganomeState cur = initial_s00;
    std::vector<EventReplayCheck> checks;
    checks.reserve(events.size());

    for (const auto& ev : events) {
        std::string pre_hash = compute_state_canonical_sha256(cur);
        bool pre_ok = (pre_hash == ev.prev_state_sha256);

        apply_evolution_event(cur, ev, trusted_registry);
        std::string post_hash = compute_state_canonical_sha256(cur);
        bool post_ok = (post_hash == ev.post_state_sha256);
        auto mdl = compute_mdl_and_verify_kraft(cur);

        checks.push_back(EventReplayCheck{
            ev.seq_no,
            ev.event_id,
            event_type_name(ev.type),
            pre_ok,
            post_ok,
            mdl.kraft_roundtrip_ok && mdl.prefix_free_canary_ok && mdl.full_state_lossless_eq_ok,
            post_hash
        });
    }
    if (final_state_out) *final_state_out = std::move(cur);
    return checks;
}

} // namespace fn_exp

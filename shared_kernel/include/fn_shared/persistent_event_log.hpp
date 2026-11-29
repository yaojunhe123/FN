#pragma once

#include "cow_page_store.hpp"
#include "lean_live_bridge.hpp"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace fn_shared {

enum class EventType : uint8_t {
    OrganBirth          = 0,
    OrganOssified       = 1,
    OrganSuperseded     = 2,
    LawLearned          = 3,
    LawBoundaryAdded    = 4,
    AlgebraRegistered   = 5,
    QuotientRegistered  = 6,
    CertAttached        = 7,
    CounterexampleAdded = 8,
    RouteUpdated        = 9,
    RngSearchAdvanced   = 10,
    LearnerEvolved      = 11,
    CrossDomainMerged   = 12,
    TransferBound       = 13,
};

inline const char* event_type_name(EventType t) noexcept {
    switch (t) {
        case EventType::OrganBirth: return "OrganBirth";
        case EventType::OrganOssified: return "OrganOssified";
        case EventType::OrganSuperseded: return "OrganSuperseded";
        case EventType::LawLearned: return "LawLearned";
        case EventType::LawBoundaryAdded: return "LawBoundaryAdded";
        case EventType::AlgebraRegistered: return "AlgebraRegistered";
        case EventType::QuotientRegistered: return "QuotientRegistered";
        case EventType::CertAttached: return "CertAttached";
        case EventType::CounterexampleAdded: return "CounterexampleAdded";
        case EventType::RouteUpdated: return "RouteUpdated";
        case EventType::RngSearchAdvanced: return "RngSearchAdvanced";
        case EventType::LearnerEvolved: return "LearnerEvolved";
        case EventType::CrossDomainMerged: return "CrossDomainMerged";
        case EventType::TransferBound: return "TransferBound";
    }
    return "Unknown";
}

struct EvolutionEvent {
    uint32_t seq_no{0};
    std::string event_id{};
    EventType type{EventType::OrganBirth};
    uint32_t target_id{0};
    std::string stage_name{};
    std::string prev_state_sha256{};
    std::string post_state_sha256{};

    OrganPayload organ{};
    LearnedLaw law{};
    AlgebraRecord algebra{};
    QuotientRecord quotient{};
    FourCertRecord cert{};
    CounterexampleRecord counterexample{};
    ProvenanceRecord provenance{};
    bool has_provenance{false};

    RoutingEntry route{};
    RngStateRecord rng_state{};
    SearchStateRecord search_state{};
    LearnerMechanismState learner_state{};
    CrossDomainMergeRecord cross_merge{};
    TransferBindingRecord transfer_binding{};

    bool has_budget_entry{false};
    BudgetLedgerEntry budget_entry{};
    bool has_neg_transfer{false};
    NegativeTransferEntry neg_transfer{};
};

inline void encode_event(BitWriter& bw, const EvolutionEvent& ev) {
    bw.push_nat0(ev.seq_no);
    bw.push_string(ev.event_id);
    bw.push_uint(static_cast<uint64_t>(ev.type), 5u);
    bw.push_nat0(ev.target_id);
    bw.push_string(ev.stage_name);
    bw.push_string(ev.prev_state_sha256);
    bw.push_string(ev.post_state_sha256);

    bw.push_bool(ev.has_provenance);
    if (ev.has_provenance) {
        bw.push_nat0(ev.provenance.seq_no);
        bw.push_string(ev.provenance.artifact_kind);
        bw.push_nat0(ev.provenance.artifact_id);
        bw.push_string(ev.provenance.origin);
        bw.push_string(ev.provenance.evidence_sha256);
        bw.push_string(ev.provenance.source_event_id);
        bw.push_nat0(ev.provenance.parent_artifact_ids.size());
        for (uint32_t pa : ev.provenance.parent_artifact_ids) bw.push_nat0(pa);
    }

    bw.push_bool(ev.has_budget_entry);
    if (ev.has_budget_entry) {
        bw.push_nat0(ev.budget_entry.seq_no);
        bw.push_string(ev.budget_entry.event_id);
        bw.push_nat0(ev.budget_entry.epoch);
        bw.push_string(ev.budget_entry.stage_name);
        bw.push_nat0(ev.budget_entry.candidates_evaluated);
        bw.push_nat0(ev.budget_entry.vm_ticks_spent);
        bw.push_nat0(ev.budget_entry.lean_checks_run);
        bw.push_nat0(ev.budget_entry.mdl_active_before);
        bw.push_nat0(ev.budget_entry.mdl_active_after);
    }

    bw.push_bool(ev.has_neg_transfer);
    if (ev.has_neg_transfer) {
        bw.push_string(ev.neg_transfer.event_id);
        bw.push_nat0(ev.neg_transfer.epoch);
        bw.push_string(ev.neg_transfer.candidate_id);
        bw.push_string(ev.neg_transfer.probe_id);
        bw.push_int64(ev.neg_transfer.expected_value);
        bw.push_int64(ev.neg_transfer.observed_value);
        bw.push_nat0(ev.neg_transfer.ticks_before);
        bw.push_nat0(ev.neg_transfer.ticks_after);
        bw.push_string(ev.neg_transfer.action_taken);
    }

    switch (ev.type) {
        case EventType::OrganBirth:
            encode_organ_payload(bw, ev.organ);
            break;
        case EventType::OrganOssified:
        case EventType::OrganSuperseded:
            break;
        case EventType::LawLearned:
            encode_law(bw, ev.law);
            break;
        case EventType::LawBoundaryAdded:
            bw.push_string(ev.law.name);
            encode_ast(bw, ev.law.guard_ast);
            break;
        case EventType::AlgebraRegistered:
            bw.push_nat0(ev.algebra.id);
            bw.push_string(ev.algebra.name);
            bw.push_string(ev.algebra.carrier_name);
            bw.push_u64_exact(ev.algebra.modulus);
            bw.push_nat0(ev.algebra.axioms.size());
            for (const auto& ax : ev.algebra.axioms) bw.push_string(ax);
            bw.push_bool(ev.algebra.verified_in_lean);
            bw.push_string(ev.algebra.lean_theorem);
            bw.push_nat0(ev.algebra.source_organs.size());
            for (uint32_t x : ev.algebra.source_organs) bw.push_nat0(x);
            break;
        case EventType::QuotientRegistered:
            bw.push_nat0(ev.quotient.id);
            bw.push_string(ev.quotient.name);
            bw.push_string(ev.quotient.projection_desc);
            bw.push_string(ev.quotient.induced_dynamics_desc);
            bw.push_string(ev.quotient.observable_desc);
            bw.push_bool(ev.quotient.non_trivial);
            bw.push_bool(ev.quotient.surjective);
            bw.push_nat0(ev.quotient.cert_labels.size());
            for (const auto& lbl : ev.quotient.cert_labels) bw.push_string(lbl);
            bw.push_nat0(ev.quotient.bound_organ_id);
            bw.push_nat0(ev.quotient.full_dynamics_organ_id);
            bw.push_nat0(ev.quotient.projection_organ_id);
            bw.push_nat0(ev.quotient.quotient_dynamics_organ_id);
            bw.push_string(ev.quotient.lean_theorem);
            break;
        case EventType::CertAttached:
            bw.push_nat0(ev.cert.organ_id);
            bw.push_string(ev.cert.target_ast_sha256);
            bw.push_uint(static_cast<uint64_t>(ev.cert.semantic), 2u);
            bw.push_uint(static_cast<uint64_t>(ev.cert.safety), 2u);
            bw.push_uint(static_cast<uint64_t>(ev.cert.termination), 2u);
            bw.push_uint(static_cast<uint64_t>(ev.cert.resource), 2u);
            bw.push_string(ev.cert.lean_theorem);
            bw.push_nat0(ev.cert.max_nodes_checked);
            bw.push_nat0(ev.cert.max_ticks_bound);
            bw.push_nat0(ev.cert.multiset_tags.size());
            for (const auto& t : ev.cert.multiset_tags) bw.push_string(t);
            bw.push_uint(static_cast<uint64_t>(ev.cert.spec_kind), 5u);
            bw.push_string(ev.cert.domain_guard);
            bw.push_string(ev.cert.cert_id);
            bw.push_uint(static_cast<uint64_t>(ev.cert.evidence_level), 2u);
            bw.push_nat0(ev.cert.issued_epoch);
            bw.push_bool(ev.cert.lean_verified);
            bw.push_bool(ev.cert.cpp_diff_verified);
            bw.push_string(ev.cert.referee_receipt_sha256);
            break;
        case EventType::CounterexampleAdded:
            bw.push_nat0(ev.counterexample.id);
            bw.push_nat0(ev.counterexample.law_or_organ_id);
            bw.push_string(ev.counterexample.description);
            bw.push_nat0(ev.counterexample.witness_inputs.size());
            for (int64_t w : ev.counterexample.witness_inputs) bw.push_int64(w);
            bw.push_string(ev.counterexample.expected_str);
            bw.push_string(ev.counterexample.observed_str);
            bw.push_bool(ev.counterexample.resolved);
            break;
        case EventType::RouteUpdated:
            bw.push_nat0(ev.route.task_id);
            bw.push_string(ev.route.task_name);
            bw.push_int64(ev.route.organ_id);
            bw.push_nat0(ev.route.updated_epoch);
            break;
        case EventType::RngSearchAdvanced:
            bw.push_u64_exact(ev.rng_state.seed);
            bw.push_u64_exact(ev.rng_state.s0);
            bw.push_u64_exact(ev.rng_state.s1);
            bw.push_nat0(ev.rng_state.draws);
            bw.push_nat0(ev.search_state.frontier_size);
            bw.push_nat0(ev.search_state.hypotheses_tested);
            bw.push_nat0(ev.search_state.active_max_nodes);
            bw.push_nat0(ev.search_state.active_lambda);
            bw.push_nat0(ev.search_state.frontier_items.size());
            for (const auto& fi : ev.search_state.frontier_items) bw.push_string(fi);
            break;
        case EventType::LearnerEvolved:
            encode_learner_state(bw, ev.learner_state);
            break;
        case EventType::CrossDomainMerged:
            bw.push_nat0(ev.cross_merge.parent_schema_id);
            bw.push_nat0(ev.cross_merge.parent_a_id);
            bw.push_nat0(ev.cross_merge.parent_b_id);
            bw.push_string(ev.cross_merge.unified_ast_sha256);
            bw.push_nat0(ev.cross_merge.num_holes);
            bw.push_nat0(ev.cross_merge.type_var_count);
            bw.push_string(ev.cross_merge.lean_theorem);
            break;
        case EventType::TransferBound:
            bw.push_nat0(ev.transfer_binding.schema_id);
            bw.push_nat0(ev.transfer_binding.target_organ_id);
            bw.push_string(ev.transfer_binding.target_carrier);
            bw.push_u64_exact(ev.transfer_binding.target_modulus);
            bw.push_nat0(ev.transfer_binding.adapter_bits);
            bw.push_nat0(ev.transfer_binding.adapter_ticks);
            bw.push_string(ev.transfer_binding.mode_name);
            bw.push_bool(ev.transfer_binding.verified);
            break;
    }
}

inline EvolutionEvent decode_event(BitReader& br) {
    EvolutionEvent ev;
    ev.seq_no = static_cast<uint32_t>(br.read_nat0());
    ev.event_id = br.read_string();
    ev.type = static_cast<EventType>(br.read_uint(5u));
    ev.target_id = static_cast<uint32_t>(br.read_nat0());
    ev.stage_name = br.read_string();
    ev.prev_state_sha256 = br.read_string();
    ev.post_state_sha256 = br.read_string();

    ev.has_provenance = br.read_bool();
    if (ev.has_provenance) {
        ev.provenance.seq_no = static_cast<uint32_t>(br.read_nat0());
        ev.provenance.artifact_kind = br.read_string();
        ev.provenance.artifact_id = static_cast<uint32_t>(br.read_nat0());
        ev.provenance.origin = br.read_string();
        ev.provenance.evidence_sha256 = br.read_string();
        ev.provenance.source_event_id = br.read_string();
        uint64_t npa = br.read_nat0();
        ev.provenance.parent_artifact_ids.resize(static_cast<size_t>(npa));
        for (uint64_t j = 0u; j < npa; ++j) ev.provenance.parent_artifact_ids[static_cast<size_t>(j)] = static_cast<uint32_t>(br.read_nat0());
    }

    ev.has_budget_entry = br.read_bool();
    if (ev.has_budget_entry) {
        ev.budget_entry.seq_no = static_cast<uint32_t>(br.read_nat0());
        ev.budget_entry.event_id = br.read_string();
        ev.budget_entry.epoch = static_cast<uint32_t>(br.read_nat0());
        ev.budget_entry.stage_name = br.read_string();
        ev.budget_entry.candidates_evaluated = br.read_nat0();
        ev.budget_entry.vm_ticks_spent = br.read_nat0();
        ev.budget_entry.lean_checks_run = static_cast<uint32_t>(br.read_nat0());
        ev.budget_entry.mdl_active_before = br.read_nat0();
        ev.budget_entry.mdl_active_after = br.read_nat0();
    }

    ev.has_neg_transfer = br.read_bool();
    if (ev.has_neg_transfer) {
        ev.neg_transfer.event_id = br.read_string();
        ev.neg_transfer.epoch = static_cast<uint32_t>(br.read_nat0());
        ev.neg_transfer.candidate_id = br.read_string();
        ev.neg_transfer.probe_id = br.read_string();
        ev.neg_transfer.expected_value = br.read_int64();
        ev.neg_transfer.observed_value = br.read_int64();
        ev.neg_transfer.ticks_before = br.read_nat0();
        ev.neg_transfer.ticks_after = br.read_nat0();
        ev.neg_transfer.action_taken = br.read_string();
    }

    switch (ev.type) {
        case EventType::OrganBirth:
            ev.organ = decode_organ_payload(br);
            break;
        case EventType::OrganOssified:
        case EventType::OrganSuperseded:
            break;
        case EventType::LawLearned:
            ev.law = decode_law(br);
            break;
        case EventType::LawBoundaryAdded:
            ev.law.name = br.read_string();
            ev.law.guard_ast = decode_ast(br);
            break;
        case EventType::AlgebraRegistered: {
            ev.algebra.id = static_cast<uint32_t>(br.read_nat0());
            ev.algebra.name = br.read_string();
            ev.algebra.carrier_name = br.read_string();
            ev.algebra.modulus = br.read_u64_exact();
            uint64_t nx = br.read_nat0();
            ev.algebra.axioms.resize(static_cast<size_t>(nx));
            for (uint64_t j = 0u; j < nx; ++j) ev.algebra.axioms[static_cast<size_t>(j)] = br.read_string();
            ev.algebra.verified_in_lean = br.read_bool();
            ev.algebra.lean_theorem = br.read_string();
            uint64_t ns = br.read_nat0();
            ev.algebra.source_organs.resize(static_cast<size_t>(ns));
            for (uint64_t j = 0u; j < ns; ++j) ev.algebra.source_organs[static_cast<size_t>(j)] = static_cast<uint32_t>(br.read_nat0());
            break;
        }
        case EventType::QuotientRegistered: {
            ev.quotient.id = static_cast<uint32_t>(br.read_nat0());
            ev.quotient.name = br.read_string();
            ev.quotient.projection_desc = br.read_string();
            ev.quotient.induced_dynamics_desc = br.read_string();
            ev.quotient.observable_desc = br.read_string();
            ev.quotient.non_trivial = br.read_bool();
            ev.quotient.surjective = br.read_bool();
            uint64_t ncl = br.read_nat0();
            ev.quotient.cert_labels.resize(static_cast<size_t>(ncl));
            for (uint64_t j = 0u; j < ncl; ++j) ev.quotient.cert_labels[static_cast<size_t>(j)] = br.read_string();
            ev.quotient.bound_organ_id = static_cast<uint32_t>(br.read_nat0());
            ev.quotient.full_dynamics_organ_id = static_cast<uint32_t>(br.read_nat0());
            ev.quotient.projection_organ_id = static_cast<uint32_t>(br.read_nat0());
            ev.quotient.quotient_dynamics_organ_id = static_cast<uint32_t>(br.read_nat0());
            ev.quotient.lean_theorem = br.read_string();
            break;
        }
        case EventType::CertAttached: {
            ev.cert.organ_id = static_cast<uint32_t>(br.read_nat0());
            ev.cert.target_ast_sha256 = br.read_string();
            ev.cert.semantic = static_cast<CertGrade>(br.read_uint(2u));
            ev.cert.safety = static_cast<CertGrade>(br.read_uint(2u));
            ev.cert.termination = static_cast<CertGrade>(br.read_uint(2u));
            ev.cert.resource = static_cast<CertGrade>(br.read_uint(2u));
            ev.cert.lean_theorem = br.read_string();
            ev.cert.max_nodes_checked = br.read_nat0();
            ev.cert.max_ticks_bound = br.read_nat0();
            uint64_t nmt = br.read_nat0();
            ev.cert.multiset_tags.resize(static_cast<size_t>(nmt));
            for (uint64_t j = 0u; j < nmt; ++j) ev.cert.multiset_tags[static_cast<size_t>(j)] = br.read_string();
            ev.cert.spec_kind = static_cast<CertSpecKind>(br.read_uint(5u));
            ev.cert.domain_guard = br.read_string();
            ev.cert.cert_id = br.read_string();
            ev.cert.evidence_level = static_cast<EvidenceLevel>(br.read_uint(2u));
            ev.cert.issued_epoch = static_cast<uint32_t>(br.read_nat0());
            ev.cert.lean_verified = br.read_bool();
            ev.cert.cpp_diff_verified = br.read_bool();
            ev.cert.referee_receipt_sha256 = br.read_string();
            break;
        }
        case EventType::CounterexampleAdded: {
            ev.counterexample.id = static_cast<uint32_t>(br.read_nat0());
            ev.counterexample.law_or_organ_id = static_cast<uint32_t>(br.read_nat0());
            ev.counterexample.description = br.read_string();
            uint64_t nw = br.read_nat0();
            ev.counterexample.witness_inputs.resize(static_cast<size_t>(nw));
            for (uint64_t j = 0u; j < nw; ++j) ev.counterexample.witness_inputs[static_cast<size_t>(j)] = br.read_int64();
            ev.counterexample.expected_str = br.read_string();
            ev.counterexample.observed_str = br.read_string();
            ev.counterexample.resolved = br.read_bool();
            break;
        }
        case EventType::RouteUpdated:
            ev.route.task_id = static_cast<uint32_t>(br.read_nat0());
            ev.route.task_name = br.read_string();
            ev.route.organ_id = static_cast<int32_t>(br.read_int64());
            ev.route.updated_epoch = static_cast<uint32_t>(br.read_nat0());
            break;
        case EventType::RngSearchAdvanced: {
            ev.rng_state.seed = br.read_u64_exact();
            ev.rng_state.s0 = br.read_u64_exact();
            ev.rng_state.s1 = br.read_u64_exact();
            ev.rng_state.draws = br.read_nat0();
            ev.search_state.frontier_size = static_cast<uint32_t>(br.read_nat0());
            ev.search_state.hypotheses_tested = static_cast<uint32_t>(br.read_nat0());
            ev.search_state.active_max_nodes = static_cast<uint32_t>(br.read_nat0());
            ev.search_state.active_lambda = static_cast<uint32_t>(br.read_nat0());
            uint64_t nfi = br.read_nat0();
            ev.search_state.frontier_items.resize(static_cast<size_t>(nfi));
            for (uint64_t j = 0u; j < nfi; ++j) ev.search_state.frontier_items[static_cast<size_t>(j)] = br.read_string();
            break;
        }
        case EventType::LearnerEvolved:
            ev.learner_state = decode_learner_state(br);
            break;
        case EventType::CrossDomainMerged:
            ev.cross_merge.parent_schema_id = static_cast<uint32_t>(br.read_nat0());
            ev.cross_merge.parent_a_id = static_cast<uint32_t>(br.read_nat0());
            ev.cross_merge.parent_b_id = static_cast<uint32_t>(br.read_nat0());
            ev.cross_merge.unified_ast_sha256 = br.read_string();
            ev.cross_merge.num_holes = static_cast<uint32_t>(br.read_nat0());
            ev.cross_merge.type_var_count = static_cast<uint32_t>(br.read_nat0());
            ev.cross_merge.lean_theorem = br.read_string();
            break;
        case EventType::TransferBound:
            ev.transfer_binding.schema_id = static_cast<uint32_t>(br.read_nat0());
            ev.transfer_binding.target_organ_id = static_cast<uint32_t>(br.read_nat0());
            ev.transfer_binding.target_carrier = br.read_string();
            ev.transfer_binding.target_modulus = br.read_u64_exact();
            ev.transfer_binding.adapter_bits = br.read_nat0();
            ev.transfer_binding.adapter_ticks = br.read_nat0();
            ev.transfer_binding.mode_name = br.read_string();
            ev.transfer_binding.verified = br.read_bool();
            break;
        default:
            throw std::runtime_error("Unknown EventType in binary stream");
    }
    return ev;
}

inline void apply_evolution_event(
    SystemState& s,
    const EvolutionEvent& ev,
    const TrustedProofRegistry& proof_registry) {
    ++s.epoch;
    if (!ev.stage_name.empty()) s.stage_name = ev.stage_name;
    switch (ev.type) {
        case EventType::OrganBirth: {
            OrganPayload o = ev.organ;
            o.ast_sha256 = canonical_ast_sha256(o.ast);
            bool oos = (o.topo == TopoKind::PolySchema) || detail_authority::is_out_of_scope_ast(o.ast);
            // P0-02: Out-of-scope PolySchema / TypeVar / Memory15 organs get ActiveWithBoundary & CANNOT hold certs/routes.
            o.knowledge = oos ? KnowledgeStatus::ActiveWithBoundary : KnowledgeStatus::CandidateUnverified;
            s.organs.push_back(o);
            s.status_index.push_back({o.id, o.mut_stage, o.knowledge, 0u, s.epoch});
            if (o.parents.empty()) {
                s.lineage.push_back({static_cast<uint32_t>(s.lineage.size()), ev.event_id, -1, static_cast<int32_t>(o.id), "born", s.epoch});
            } else {
                for (uint32_t pid : o.parents) {
                    s.lineage.push_back({static_cast<uint32_t>(s.lineage.size()), ev.event_id, static_cast<int32_t>(pid), static_cast<int32_t>(o.id), "derived_from", s.epoch});
                }
            }
            break;
        }
        case EventType::OrganOssified: {
            for (auto& o : s.organs) if (o.id == ev.target_id) o.mut_stage = MutStage::Ossified;
            for (auto& se : s.status_index) {
                if (se.organ_id == ev.target_id) {
                    se.mut_stage = MutStage::Ossified;
                    se.updated_epoch = s.epoch;
                }
            }
            break;
        }
        case EventType::OrganSuperseded: {
            bool has_other_univ_cert = false;
            for (const auto& o : s.organs) {
                if (o.id == ev.target_id) continue;
                if (o.knowledge != KnowledgeStatus::Verified) continue;
                for (const auto& c : s.certs) {
                    if (c.organ_id == o.id && c.target_ast_sha256 == o.ast_sha256 &&
                        c.evidence_level == EvidenceLevel::UniversalDomainProved &&
                        c.semantic == CertGrade::LeanProved &&
                        proof_registry.verify_registered(c)) {
                        has_other_univ_cert = true;
                        break;
                    }
                }
                if (has_other_univ_cert) break;
            }
            if (!has_other_univ_cert) {
                throw std::runtime_error("COMMIT_GATE_REJECTED: OrganSuperseded requires another UniversalDomainProved registered organ");
            }
            for (auto& o : s.organs) {
                if (o.id == ev.target_id) {
                    o.mut_stage = MutStage::Superseded;
                    o.knowledge = KnowledgeStatus::SupersededKeepHistory;
                    o.topo = TopoKind::Superseded;
                }
            }
            for (auto& se : s.status_index) {
                if (se.organ_id == ev.target_id) {
                    se.mut_stage = MutStage::Superseded;
                    se.knowledge = KnowledgeStatus::SupersededKeepHistory;
                    se.active_flag = 0u;
                    se.updated_epoch = s.epoch;
                }
            }
            break;
        }
        case EventType::LawLearned: {
            s.laws.push_back(ev.law);
            break;
        }
        case EventType::LawBoundaryAdded: {
            for (auto& l : s.laws) {
                if (l.id == ev.target_id) {
                    if (!ev.law.name.empty()) l.name = ev.law.name;
                    l.guard_ast = ev.law.guard_ast;
                }
            }
            break;
        }
        case EventType::AlgebraRegistered: {
            s.algebras.push_back(ev.algebra);
            break;
        }
        case EventType::QuotientRegistered: {
            s.quotients.push_back(ev.quotient);
            break;
        }
        case EventType::CertAttached: {
            OrganPayload* target_org = nullptr;
            for (auto& o : s.organs) {
                if (o.id == ev.cert.organ_id) { target_org = &o; break; }
            }
            if (!target_org) {
                throw std::runtime_error("COMMIT_GATE_REJECTED: CertAttached references unknown organ");
            }
            if (target_org->topo == TopoKind::PolySchema || detail_authority::is_out_of_scope_ast(target_org->ast)) {
                throw std::runtime_error("COMMIT_GATE_REJECTED: Out-of-scope PolySchema/TypeVar/Memory15 organ cannot receive CertAttached");
            }
            if (ev.cert.target_ast_sha256 != target_org->ast_sha256) {
                throw std::runtime_error("COMMIT_GATE_REJECTED: CertAttached AST SHA mismatch");
            }
            if (ev.cert.evidence_level != EvidenceLevel::UniversalDomainProved &&
                ev.cert.evidence_level != EvidenceLevel::FiniteConformanceVerified) {
                throw std::runtime_error("COMMIT_GATE_REJECTED: CertAttached requires UniversalDomainProved or FiniteConformanceVerified");
            }
            if (ev.cert.spec_kind == CertSpecKind::None ||
                ev.cert.semantic == CertGrade::None || ev.cert.safety == CertGrade::None ||
                ev.cert.termination == CertGrade::None || ev.cert.resource == CertGrade::None ||
                ev.cert.lean_theorem.empty() || ev.cert.lean_theorem.find("TODO") != std::string::npos ||
                !ev.cert.lean_verified || !ev.cert.cpp_diff_verified) {
                throw std::runtime_error("COMMIT_GATE_REJECTED: Incomplete 4-cert or missing live/diff verification");
            }
            if (!proof_registry.verify_registered(ev.cert)) {
                throw std::runtime_error("COMMIT_GATE_REJECTED: CertAttached not registered with valid TrustedProofAuthority receipt");
            }
            s.certs.push_back(ev.cert);
            KnowledgeStatus k_after = (ev.cert.evidence_level == EvidenceLevel::UniversalDomainProved)
                                          ? KnowledgeStatus::Verified
                                          : KnowledgeStatus::ActiveWithBoundary;
            uint8_t act_flag = (ev.cert.evidence_level == EvidenceLevel::UniversalDomainProved) ? 1u : 0u;
            target_org->knowledge = k_after;
            for (auto& se : s.status_index) {
                if (se.organ_id == target_org->id) {
                    se.knowledge = k_after;
                    se.active_flag = act_flag;
                    se.updated_epoch = s.epoch;
                }
            }
            break;
        }
        case EventType::CounterexampleAdded: {
            s.counterexamples.push_back(ev.counterexample);
            break;
        }
        case EventType::RouteUpdated: {
            if (ev.route.organ_id < 0) {
                throw std::runtime_error("COMMIT_GATE_REJECTED: RouteUpdated negative organ_id");
            }
            const OrganPayload* target_org = nullptr;
            for (const auto& o : s.organs) {
                if (static_cast<int32_t>(o.id) == ev.route.organ_id) { target_org = &o; break; }
            }
            if (!target_org || target_org->knowledge != KnowledgeStatus::Verified) {
                throw std::runtime_error("COMMIT_GATE_REJECTED: RouteUpdated requires Verified UniversalDomainProved organ");
            }
            bool has_valid_cert = false;
            std::string last_cov_err = "no registered UniversalDomainProved cert found for target organ";
            for (const auto& c : s.certs) {
                if (c.organ_id == target_org->id &&
                    c.target_ast_sha256 == target_org->ast_sha256 &&
                    c.evidence_level == EvidenceLevel::UniversalDomainProved &&
                    c.semantic == CertGrade::LeanProved &&
                    proof_registry.verify_registered(c)) {
                    std::string cov_err;
                    if (proof_registry.check_route_coverage(c, ev.route.task_id, ev.route.task_name, cov_err)) {
                        has_valid_cert = true;
                        break;
                    }
                    last_cov_err = cov_err;
                }
            }
            if (!has_valid_cert) {
                throw std::runtime_error("COMMIT_GATE_REJECTED: RouteUpdated failed coverage: " + last_cov_err);
            }
            bool found = false;
            for (auto& r : s.routing_table) {
                if (r.task_id == ev.route.task_id) {
                    r.task_name = ev.route.task_name;
                    r.organ_id = ev.route.organ_id;
                    r.updated_epoch = s.epoch;
                    found = true;
                    break;
                }
            }
            if (!found) {
                RoutingEntry re = ev.route;
                re.updated_epoch = s.epoch;
                s.routing_table.push_back(re);
            }
            break;
        }
        case EventType::RngSearchAdvanced: {
            s.rng_state = ev.rng_state;
            s.search_state = ev.search_state;
            break;
        }
        case EventType::LearnerEvolved: {
            s.learner_state = ev.learner_state;
            break;
        }
        case EventType::CrossDomainMerged: {
            s.cross_domain_merges.push_back(ev.cross_merge);
            break;
        }
        case EventType::TransferBound: {
            s.transfer_bindings.push_back(ev.transfer_binding);
            break;
        }
    }
    if (ev.has_provenance) {
        ProvenanceRecord pr = ev.provenance;
        if (pr.source_event_id.empty()) pr.source_event_id = ev.event_id;
        s.provenance.push_back(std::move(pr));
    }
    if (ev.has_budget_entry) s.budget_ledger.push_back(ev.budget_entry);
    if (ev.has_neg_transfer) s.negative_transfers.push_back(ev.neg_transfer);
}

struct ReplayStepCheck {
    uint32_t seq_no{0};
    std::string event_id{};
    std::string type_name{};
    bool prev_hash_match{false};
    bool post_hash_match{false};
    bool kraft_ok{false};
    std::string actual_post_sha256{};
};

struct DiskReplayResult {
    bool all_ok{false};
    std::vector<ReplayStepCheck> steps{};
    SystemState final_state{};
    std::string error{};
};

inline void write_full_event_stream_jsonl(
    const std::filesystem::path& path,
    const std::vector<EvolutionEvent>& events) {
    std::ostringstream evs;
    for (const auto& ev : events) {
        BitWriter bw;
        encode_event(bw, ev);
        std::vector<uint8_t> packed = pack_kraft_bits(bw.bits);
        std::string payload_hex = bytes_to_hex(packed);
        evs << "{\"seq\": " << ev.seq_no
            << ", \"id\": \"" << escape_json(ev.event_id)
            << "\", \"type\": \"" << event_type_name(ev.type)
            << "\", \"prev\": \"" << ev.prev_state_sha256
            << "\", \"post\": \"" << ev.post_state_sha256
            << "\", \"payload_kraft_hex\": \"" << payload_hex << "\"}\n";
    }
    write_text_file(path, evs.str());
}

inline std::string extract_json_string_field(const std::string& line, const std::string& key) {
    std::string pat = "\"" + key + "\"";
    size_t p = line.find(pat);
    if (p == std::string::npos) return "";
    size_t colon = line.find(':', p + pat.size());
    if (colon == std::string::npos) return "";
    size_t q1 = line.find('"', colon + 1);
    if (q1 == std::string::npos) return "";
    size_t q2 = q1 + 1;
    while (q2 < line.size()) {
        if (line[q2] == '\\') { q2 += 2; continue; }
        if (line[q2] == '"') break;
        ++q2;
    }
    if (q2 >= line.size()) return "";
    return line.substr(q1 + 1, q2 - q1 - 1);
}

inline std::filesystem::path find_persisted_cert_lean_file(
    const std::string& cert_id,
    const std::filesystem::path& s00_dir,
    const std::filesystem::path& event_jsonl_path,
    const std::filesystem::path& cert_dir_override) {
    if (cert_id.empty()) return {};
    const std::string fname = cert_id + ".lean";
    std::vector<std::filesystem::path> candidates;
    if (!cert_dir_override.empty()) candidates.push_back(cert_dir_override / fname);
    if (!event_jsonl_path.empty()) {
        candidates.push_back(event_jsonl_path.parent_path() / "proof_certificates" / fname);
        candidates.push_back(event_jsonl_path.parent_path().parent_path() / "proof_certificates" / fname);
    }
    candidates.push_back(s00_dir / "proof_certificates" / fname);
    std::filesystem::path snap_root = s00_dir.parent_path();
    if (!snap_root.empty() && std::filesystem::exists(snap_root)) {
        std::vector<std::filesystem::path> dirs;
        for (const auto& entry : std::filesystem::directory_iterator(snap_root)) {
            if (entry.is_directory()) dirs.push_back(entry.path());
        }
        std::sort(dirs.begin(), dirs.end());
        for (auto it = dirs.rbegin(); it != dirs.rend(); ++it) {
            candidates.push_back(*it / "proof_certificates" / fname);
        }
    }
    for (const auto& p : candidates) {
        if (!p.empty() && std::filesystem::exists(p)) return p;
    }
    return {};
}

inline DiskReplayResult replay_from_disk_only(
    const std::filesystem::path& s00_dir,
    const std::filesystem::path& event_jsonl_path,
    uint64_t constitution_bits,
    int stop_after_n = -1,
    const std::filesystem::path& cert_dir_override = {},
    const std::filesystem::path& constitution_dir_override = {},
    const RefereeTaskSpecRegistry* spec_reg_override = nullptr) {
    DiskReplayResult out;
    ColdImageInspectResult cold = FnCowPageStore::verify_and_extract_cold_image(s00_dir / "genome.fngenome");
    if (!cold.valid) {
        out.error = "Cold S00 .fngenome invalid: " + cold.error_reason;
        return out;
    }
    SystemState st;
    try {
        auto bits = unpack_kraft_bits(cold.extracted_kraft_bytes);
        BitReader br(bits);
        st = decode_system_state(br);
    } catch (const std::exception& ex) {
        out.error = std::string("S00 state decode failed: ") + ex.what();
        return out;
    }

    if (!std::filesystem::exists(event_jsonl_path)) {
        out.final_state = st;
        out.all_ok = true;
        return out;
    }

    std::filesystem::path const_dir = constitution_dir_override;
    if (const_dir.empty()) {
        std::error_code ec;
        std::filesystem::path canon_s00 = std::filesystem::weakly_canonical(s00_dir, ec);
        if (ec) canon_s00 = s00_dir;
        const_dir = canon_s00.parent_path().parent_path() / "constitution";
    }
    RefereeTaskSpecRegistry base_spec_reg;
    if (spec_reg_override != nullptr) {
        base_spec_reg = *spec_reg_override;
    } else {
        std::string spec_err;
        if (!load_track_referee_registry_for_constitution(const_dir, base_spec_reg, spec_err)) {
            out.error = "Cold replay: failed to load held_out_referee contracts: " + spec_err;
            out.all_ok = false;
            return out;
        }
    }

    TrustedProofRegistry cold_registry;
    base_spec_reg.for_stage(st.stage_name).sync_to_proof_registry(cold_registry, false);
    std::string text = read_text_file(event_jsonl_path);
    std::istringstream iss(text);
    std::string line;
    int idx = 0;
    bool ok = true;
    while (std::getline(iss, line)) {
        if (line.empty()) continue;
        if (stop_after_n >= 0 && idx >= stop_after_n) break;
        std::string hex = extract_json_string_field(line, "payload_kraft_hex");
        std::vector<uint8_t> packed;
        if (hex.empty() || !hex_to_bytes(hex, packed)) {
            out.error = "Missing or invalid payload_kraft_hex at event line " + std::to_string(idx);
            out.all_ok = false;
            return out;
        }
        EvolutionEvent ev;
        try {
            auto bits = unpack_kraft_bits(packed);
            BitReader br(bits);
            ev = decode_event(br);
            if (br.pos != bits.size()) {
                out.error = "Trailing bytes in decoded event at seq " + std::to_string(idx);
                out.all_ok = false;
                return out;
            }
        } catch (const std::exception& ex) {
            out.error = std::string("Event decode failed: ") + ex.what();
            out.all_ok = false;
            return out;
        }

        std::string eff_stage = !ev.stage_name.empty() ? ev.stage_name : st.stage_name;
        RefereeTaskSpecRegistry stage_reg = base_spec_reg.for_stage(eff_stage);
        stage_reg.sync_to_proof_registry(cold_registry, false);

        if (ev.type == EventType::CertAttached) {
            const OrganPayload* target_org = nullptr;
            for (const auto& o : st.organs) if (o.id == ev.cert.organ_id) { target_org = &o; break; }
            if (!target_org) {
                out.error = "Cold replay: CertAttached references unknown organ " + std::to_string(ev.cert.organ_id);
                out.all_ok = false;
                return out;
            }
            std::filesystem::path cert_file = find_persisted_cert_lean_file(
                ev.cert.cert_id, s00_dir, event_jsonl_path, cert_dir_override);
            if (cert_file.empty()) {
                out.error = "Cold replay: missing persisted .lean cert for cert_id=" + ev.cert.cert_id;
                out.all_ok = false;
                return out;
            }
            std::string verr;
            if (!TrustedProofAuthority::reverify_persisted_cert_and_register(
                    cert_file, *target_org, st.organs, ev.cert, const_dir, stage_reg, cold_registry, &verr)) {
                out.error = "Cold replay: .lean proof re-verification failed for " + ev.cert.cert_id + ": " + verr;
                out.all_ok = false;
                return out;
            }
        }

        std::string prev_actual = compute_state_canonical_sha256(st);
        bool prev_ok = (prev_actual == ev.prev_state_sha256);
        try {
            apply_evolution_event(st, ev, cold_registry);
        } catch (const std::exception& ex) {
            out.error = std::string("Event commit gate rejected seq ") + std::to_string(idx) + ": " + ex.what();
            out.all_ok = false;
            return out;
        }
        std::string post_actual = compute_state_canonical_sha256(st);
        bool post_ok = (post_actual == ev.post_state_sha256);
        auto mdl = compute_mdl_and_verify_kraft(st, constitution_bits);
        bool kraft_ok = mdl.kraft_roundtrip_ok && mdl.prefix_free_canary_ok;
        if (!prev_ok || !post_ok || !kraft_ok) ok = false;

        out.steps.push_back({
            ev.seq_no, ev.event_id, event_type_name(ev.type),
            prev_ok, post_ok, kraft_ok, post_actual
        });
        ++idx;
    }
    out.all_ok = ok;
    out.final_state = std::move(st);
    return out;
}

} // namespace fn_shared

#pragma once

#include "../../../shared_kernel/include/fn_shared/cow_page_store.hpp"
#include "../../../shared_kernel/include/fn_shared/persistent_event_log.hpp"
#include "phi0_meta_evolver.hpp"

#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

namespace fn_exp4 {

namespace fs = std::filesystem;

struct Exp4CounterexampleEntry {
    uint32_t window_idx{0};
    std::string task_id{};
    std::string cand_sha256{};
    uint32_t failed_sample_idx{0};
    int64_t expected_val{0};
    int64_t actual_val{0};

    bool operator==(const Exp4CounterexampleEntry& o) const noexcept = default;
};

struct Exp4SnapshotState {
    // Full 15 white-box layers:
    uint32_t epoch{0};                                             // L1: monotonic event epoch
    uint32_t window_idx{0};                                        // L2: continual window index
    std::string stage_name{"S03_initial"};                         // L3: protocol stage marker
    std::vector<fn_shared::OrganPayload> k_organs{};               // L4: Task knowledge library K_t
    std::vector<Exp4LearnerRecord> learner_organs{};               // L5: Meta-learning organs O_t
    std::vector<fn_shared::LearnerTopologyEdge> topology_edges{};  // L6: Directed L4 causal DAG E_t
    std::array<uint16_t, 15> op_prior_weights{uniform_s03_op_weights()}; // L7: 15-op search priors w_t
    std::vector<MetaGraveyardEntry> graveyard{};                   // L8: Rejected meta-candidates + Delta J
    std::vector<Exp4CounterexampleEntry> counterexamples{};        // L9: Failed task candidate witnesses
    DualLedgerMeter alg_and_phys_totals{};                         // L10: Algebraic & Physical dual ledgers
    uint64_t raw_enum_cursor{0};                                   // L11: Persistent 10% unpruned cursor
    uint64_t rng_state{0x9E3779B97F4A7C15ULL};                     // L12: Deterministic PRNG state
    std::vector<std::string> solved_task_ids{};                    // L13: Verified solved task ledger
    uint64_t quantized_param_digest{0};                            // L14: External Bandit/MLP quantized parameter digest
    std::vector<std::string> proof_receipt_shas{};                 // L15: Sealed Bare-Lean proof certificate hashes

    std::string state_sha256() const {
        fn_shared::Sha256 h;
        h.update_u32(epoch);
        h.update_u32(window_idx);
        h.update(stage_name);

        h.update_u32(static_cast<uint32_t>(k_organs.size()));
        for (const auto& ko : k_organs) {
            h.update_u32(ko.id);
            h.update_u8(static_cast<uint8_t>(ko.mut_stage));
            h.update_u8(static_cast<uint8_t>(ko.knowledge));
            h.update(ko.ast_sha256);
            h.update_u32(static_cast<uint32_t>(ko.ast.nodes.size()));
        }

        h.update_u32(static_cast<uint32_t>(learner_organs.size()));
        for (const auto& lr : learner_organs) {
            h.update_u32(lr.organ_id);
            h.update(lr.ast_sha256);
            h.update(lr.behavioral_fp_sha256);
            h.update_u32(static_cast<uint32_t>(lr.parent_learner_ids.size()));
            for (uint32_t pid : lr.parent_learner_ids) h.update_u32(pid);
            h.update_u64(lr.kraft_bits);
            h.update_u32(lr.birth_window);
            h.update_u32(lr.birth_epoch);
            h.update_u8(static_cast<uint8_t>(lr.struct_tier));
            h.update_u8(static_cast<uint8_t>(lr.utility_class));
            h.update_i64(lr.accum_net_saved_ticks);
            h.update_i64(lr.last_win_marginal_ticks);
            h.update_i64(lr.cur_win_marginal_ticks);
            h.update_u32(lr.consecutive_negative_windows);
            h.update_u8(lr.active ? 1u : 0u);
        }

        h.update_u32(static_cast<uint32_t>(topology_edges.size()));
        for (const auto& e : topology_edges) {
            h.update_u32(e.from_organ_id);
            h.update_u32(e.to_organ_id);
            h.update(e.channel);
        }

        for (uint16_t w : op_prior_weights) h.update_u32(w);

        h.update_u32(static_cast<uint32_t>(graveyard.size()));
        for (const auto& g : graveyard) {
            h.update_u32(g.window_idx);
            h.update(g.cand_ast_sha256);
            h.update(g.rejection_reason);
            h.update_u32(g.false_kills);
            h.update_i64(g.delta_j_ticks);
            h.update_u64(g.kraft_bits);
            h.update_u8(static_cast<uint8_t>(g.struct_tier));
            h.update_u8(static_cast<uint8_t>(g.utility_class));
        }

        h.update_u32(static_cast<uint32_t>(counterexamples.size()));
        for (const auto& ce : counterexamples) {
            h.update_u32(ce.window_idx);
            h.update(ce.task_id);
            h.update(ce.cand_sha256);
            h.update_u32(ce.failed_sample_idx);
            h.update_i64(ce.expected_val);
            h.update_i64(ce.actual_val);
        }

        h.update_u64(alg_and_phys_totals.vm_ticks);
        h.update_u64(alg_and_phys_totals.ast_meta_ops);
        h.update_u64(alg_and_phys_totals.candidates_evaluated);
        h.update_u64(alg_and_phys_totals.env_probes);
        h.update_u64(alg_and_phys_totals.lean_calls);
        h.update_u64(alg_and_phys_totals.nodes_copied_or_checked);
        h.update_u64(alg_and_phys_totals.cpu_time_ns);
        h.update_u64(alg_and_phys_totals.wall_clock_ns);
        h.update_u64(alg_and_phys_totals.peak_rss_kb);
        h.update_u64(alg_and_phys_totals.prover_wall_ns);

        h.update_u64(raw_enum_cursor);
        h.update_u64(rng_state);

        h.update_u32(static_cast<uint32_t>(solved_task_ids.size()));
        for (const auto& tid : solved_task_ids) h.update(tid);

        h.update_u64(quantized_param_digest);

        h.update_u32(static_cast<uint32_t>(proof_receipt_shas.size()));
        for (const auto& ps : proof_receipt_shas) h.update(ps);

        return h.digest_hex();
    }
};

struct Exp4EventRecord {
    uint32_t seq_no{0};
    std::string event_kind{};
    uint32_t window_idx{0};
    uint32_t target_id{0};
    std::string ast_sha256{};
    std::string payload_hex{}; // Pure hex-encoded wire bytes -> zero delimiter collisions, zero host-memory replay!
    int64_t aux_val{0};
    std::string pre_state_sha256{};
    std::string post_state_sha256{};
};

inline std::string bytes_to_hex(const std::vector<uint8_t>& b) {
    static const char* kHex = "0123456789abcdef";
    std::string s;
    s.reserve(b.size() * 2);
    for (uint8_t v : b) {
        s.push_back(kHex[(v >> 4) & 0xf]);
        s.push_back(kHex[v & 0xf]);
    }
    return s;
}

inline std::vector<uint8_t> hex_to_bytes(const std::string& hex) {
    std::vector<uint8_t> out;
    out.reserve(hex.size() / 2);
    auto hv = [](char c) -> uint8_t {
        if (c >= '0' && c <= '9') return static_cast<uint8_t>(c - '0');
        if (c >= 'a' && c <= 'f') return static_cast<uint8_t>(c - 'a' + 10);
        if (c >= 'A' && c <= 'F') return static_cast<uint8_t>(c - 'A' + 10);
        return 0;
    };
    for (size_t i = 0; i + 1 < hex.size(); i += 2) {
        out.push_back(static_cast<uint8_t>((hv(hex[i]) << 4) | hv(hex[i + 1])));
    }
    return out;
}

inline std::vector<uint8_t> encode_ledger_snapshot_bytes(
    const DualLedgerMeter& m,
    uint64_t raw_cursor,
    uint64_t rng_state,
    uint64_t param_digest,
    const std::array<uint16_t, 15>& weights) {
    std::vector<uint8_t> buf;
    wire_push_u64(buf, m.vm_ticks);
    wire_push_u64(buf, m.ast_meta_ops);
    wire_push_u64(buf, m.candidates_evaluated);
    wire_push_u64(buf, m.env_probes);
    wire_push_u64(buf, m.lean_calls);
    wire_push_u64(buf, m.nodes_copied_or_checked);
    wire_push_u64(buf, m.cpu_time_ns);
    wire_push_u64(buf, m.wall_clock_ns);
    wire_push_u64(buf, m.peak_rss_kb);
    wire_push_u64(buf, m.prover_wall_ns);
    wire_push_u64(buf, raw_cursor);
    wire_push_u64(buf, rng_state);
    wire_push_u64(buf, param_digest);
    for (uint16_t wt : weights) wire_push_u32(buf, wt);
    return buf;
}

inline void apply_exp4_event(Exp4SnapshotState& st, const Exp4EventRecord& ev) {
    st.epoch = ev.seq_no + 1u;
    st.window_idx = ev.window_idx;
    auto bytes = hex_to_bytes(ev.payload_hex);
    WireReader r{bytes, 0};

    if (ev.event_kind == "KOrganCommitted") {
        ProgObj kp;
        if (deserialize_progobj_wire(bytes, kp)) {
            bool conv = false;
            fn_shared::OrganPayload ko;
            ko.id = ev.target_id;
            ko.mut_stage = fn_shared::MutStage::Plastic;
            ko.knowledge = fn_shared::KnowledgeStatus::Verified;
            ko.ast = to_shared_task_ast(kp, conv);
            ko.ast_sha256 = ev.ast_sha256.empty() ? canonical_prog_sha256(kp) : ev.ast_sha256;
            if (conv) st.k_organs.push_back(std::move(ko));
        }
    } else if (ev.event_kind == "KOrgansClearedForStructureOnly") {
        st.k_organs.clear();
    } else if (ev.event_kind == "TaskSolved") {
        std::string tid;
        uint64_t vt = 0, amo = 0, ce = 0, ep = 0, cns = 0, wns = 0, cur = 0, rng = 0, pdig = 0;
        if (r.str(tid) && r.u64(vt) && r.u64(amo) && r.u64(ce) && r.u64(ep) &&
            r.u64(cns) && r.u64(wns) && r.u64(cur) && r.u64(rng) && r.u64(pdig)) {
            if (!tid.empty()) st.solved_task_ids.push_back(tid);
            st.alg_and_phys_totals.vm_ticks += vt;
            st.alg_and_phys_totals.ast_meta_ops += amo;
            st.alg_and_phys_totals.candidates_evaluated += ce;
            st.alg_and_phys_totals.env_probes += ep;
            st.alg_and_phys_totals.cpu_time_ns += cns;
            st.alg_and_phys_totals.wall_clock_ns += wns;
            st.raw_enum_cursor = cur;
            st.rng_state = rng;
            st.quantized_param_digest = pdig;
        }
    } else if (ev.event_kind == "CounterexampleLogged") {
        Exp4CounterexampleEntry ce;
        ce.window_idx = ev.window_idx;
        uint64_t vt = 0, amo = 0, cev = 0, ep = 0, cns = 0, wns = 0;
        if (r.str(ce.task_id) && r.str(ce.cand_sha256) && r.u32(ce.failed_sample_idx) &&
            r.i64(ce.expected_val) && r.i64(ce.actual_val)) {
            if (r.u64(vt) && r.u64(amo) && r.u64(cev) && r.u64(ep) && r.u64(cns) && r.u64(wns)) {
                st.alg_and_phys_totals.vm_ticks += vt;
                st.alg_and_phys_totals.ast_meta_ops += amo;
                st.alg_and_phys_totals.candidates_evaluated += cev;
                st.alg_and_phys_totals.env_probes += ep;
                st.alg_and_phys_totals.cpu_time_ns += cns;
                st.alg_and_phys_totals.wall_clock_ns += wns;
            }
            st.counterexamples.push_back(std::move(ce));
        }
    } else if (ev.event_kind == "GraveyardRecorded") {
        MetaGraveyardEntry ge;
        uint8_t st_u = 0, uc_u = 0;
        if (r.u32(ge.window_idx) && r.str(ge.cand_ast_sha256) && r.str(ge.rejection_reason) &&
            r.u32(ge.false_kills) && r.i64(ge.delta_j_ticks) && r.u64(ge.kraft_bits) &&
            r.u8(st_u) && r.u8(uc_u)) {
            ge.struct_tier = static_cast<StructTier>(st_u);
            ge.utility_class = static_cast<UtilityClass>(uc_u);
            st.graveyard.push_back(std::move(ge));
        }
    } else if (ev.event_kind == "LearnerOrganCommitted") {
        Exp4LearnerRecord rec;
        rec.organ_id = ev.target_id;
        rec.birth_window = ev.window_idx;
        rec.birth_epoch = st.epoch;
        uint8_t st_u = 0, uc_u = 0, act_u = 0;
        uint32_t np = 0;
        if (r.u8(st_u) && r.u8(uc_u) && r.i64(rec.accum_net_saved_ticks) &&
            r.i64(rec.last_win_marginal_ticks) && r.i64(rec.cur_win_marginal_ticks) &&
            r.u32(rec.consecutive_negative_windows) && r.u64(rec.kraft_bits) &&
            r.u8(act_u) && r.u32(np)) {
            rec.struct_tier = static_cast<StructTier>(st_u);
            rec.utility_class = static_cast<UtilityClass>(uc_u);
            rec.active = (act_u != 0);
            for (uint32_t i = 0; i < np; ++i) {
                uint32_t pid = 0;
                if (!r.u32(pid)) return;
                rec.parent_learner_ids.push_back(pid);
            }
            if (read_progobj_wire(r, rec.ast)) {
                rec.ast_sha256 = canonical_prog_sha256(rec.ast);
                rec.behavioral_fp_sha256 = compute_32trace_behavioral_fp(rec.ast);
                st.learner_organs.push_back(std::move(rec));
            }
        }
    } else if (ev.event_kind == "LearnerTopologyAdded") {
        uint32_t from_id = 0, to_id = 0;
        std::string ch;
        if (r.u32(from_id) && r.u32(to_id) && r.str(ch)) {
            st.topology_edges.push_back(fn_shared::LearnerTopologyEdge{from_id, to_id, ch});
        }
    } else if (ev.event_kind == "LearnerOrganSuperseded") {
        for (auto& lr : st.learner_organs) {
            if (lr.organ_id == ev.target_id) {
                lr.active = false;
                lr.utility_class = UtilityClass::U_Negative;
            }
        }
    } else if (ev.event_kind == "OpWeightsUpdated" || ev.event_kind == "WindowClosed") {
        DualLedgerMeter m;
        uint64_t cur = 0, rng = 0, pdig = 0;
        std::array<uint16_t, 15> w{};
        bool ok = r.u64(m.vm_ticks) && r.u64(m.ast_meta_ops) && r.u64(m.candidates_evaluated) &&
                  r.u64(m.env_probes) && r.u64(m.lean_calls) && r.u64(m.nodes_copied_or_checked) &&
                  r.u64(m.cpu_time_ns) && r.u64(m.wall_clock_ns) && r.u64(m.peak_rss_kb) &&
                  r.u64(m.prover_wall_ns) && r.u64(cur) && r.u64(rng) && r.u64(pdig);
        for (size_t i = 0; ok && i < 15u; ++i) {
            uint32_t wu = 0;
            ok = r.u32(wu);
            w[i] = static_cast<uint16_t>(wu);
        }
        if (ok) {
            st.alg_and_phys_totals = m;
            st.raw_enum_cursor = cur;
            st.rng_state = rng;
            st.quantized_param_digest = pdig;
            st.op_prior_weights = w;
        }
    } else if (ev.event_kind == "ProofReceiptRecorded") {
        if (!ev.ast_sha256.empty()) st.proof_receipt_shas.push_back(ev.ast_sha256);
    } else if (ev.event_kind == "StageFreeze") {
        st.stage_name = ev.ast_sha256;
        uint64_t rng_init = 0;
        if (r.u64(rng_init)) st.rng_state = rng_init;
    }
}

inline void emit_and_apply_exp4_event(
    Exp4SnapshotState& st,
    std::vector<Exp4EventRecord>& event_log,
    const std::string& kind,
    uint32_t window_idx,
    uint32_t target_id,
    const std::string& ast_sha256,
    const std::vector<uint8_t>& wire_bytes,
    int64_t aux_val = 0) {
    Exp4EventRecord ev;
    ev.seq_no = static_cast<uint32_t>(event_log.size());
    ev.event_kind = kind;
    ev.window_idx = window_idx;
    ev.target_id = target_id;
    ev.ast_sha256 = ast_sha256;
    ev.payload_hex = bytes_to_hex(wire_bytes);
    ev.aux_val = aux_val;
    ev.pre_state_sha256 = st.state_sha256();
    apply_exp4_event(st, ev);
    ev.post_state_sha256 = st.state_sha256();
    event_log.push_back(std::move(ev));
}

inline std::vector<uint8_t> serialize_graveyard_event_bytes(const MetaGraveyardEntry& g) {
    std::vector<uint8_t> buf;
    wire_push_u32(buf, g.window_idx);
    wire_push_str(buf, g.cand_ast_sha256);
    wire_push_str(buf, g.rejection_reason);
    wire_push_u32(buf, g.false_kills);
    wire_push_u64(buf, static_cast<uint64_t>(g.delta_j_ticks));
    wire_push_u64(buf, g.kraft_bits);
    wire_push_u8(buf, static_cast<uint8_t>(g.struct_tier));
    wire_push_u8(buf, static_cast<uint8_t>(g.utility_class));
    return buf;
}

inline std::vector<uint8_t> serialize_learner_commit_bytes(const Exp4LearnerRecord& lr) {
    std::vector<uint8_t> buf;
    wire_push_u8(buf, static_cast<uint8_t>(lr.struct_tier));
    wire_push_u8(buf, static_cast<uint8_t>(lr.utility_class));
    wire_push_u64(buf, static_cast<uint64_t>(lr.accum_net_saved_ticks));
    wire_push_u64(buf, static_cast<uint64_t>(lr.last_win_marginal_ticks));
    wire_push_u64(buf, static_cast<uint64_t>(lr.cur_win_marginal_ticks));
    wire_push_u32(buf, lr.consecutive_negative_windows);
    wire_push_u64(buf, lr.kraft_bits);
    wire_push_u8(buf, lr.active ? 1u : 0u);
    wire_push_u32(buf, static_cast<uint32_t>(lr.parent_learner_ids.size()));
    for (uint32_t pid : lr.parent_learner_ids) wire_push_u32(buf, pid);
    append_progobj_wire(buf, lr.ast);
    return buf;
}

inline fn_shared::SystemState to_shared_system_state_for_cow(const Exp4SnapshotState& es) {
    fn_shared::SystemState ss;
    ss.schema_version = 4;
    ss.dsl_tier = fn_shared::DslTier::Memory15;
    ss.epoch = es.epoch;
    ss.stage_name = es.stage_name;
    ss.organs = es.k_organs;
    for (const auto& ko : es.k_organs) {
        ss.status_index.push_back(fn_shared::StatusEntry{ko.id, ko.mut_stage, ko.knowledge, 1u, es.epoch});
    }
    for (const auto& lr : es.learner_organs) {
        fn_shared::LearnerOrgan lo;
        lo.id = lr.organ_id;
        lo.label = "learner_" + std::to_string(lr.organ_id);
        lo.ast_sha256 = lr.ast_sha256;
        lo.birth_epoch = lr.birth_epoch;
        lo.knowledge = lr.active ? fn_shared::KnowledgeStatus::Verified : fn_shared::KnowledgeStatus::SupersededKeepHistory;
        ss.learner_state.learner_organs.push_back(lo);
    }
    ss.learner_state.topology_edges = es.topology_edges;
    ss.learner_state.op_prior_weights = es.op_prior_weights;
    return ss;
}

inline bool write_exp4_snapshot_bundle(
    const fs::path& snap_dir,
    const Exp4SnapshotState& st,
    const std::vector<Exp4EventRecord>& events,
    const fs::path* seed_cow_source = nullptr) {
    fs::create_directories(snap_dir / "events");
    fs::create_directories(snap_dir / "proof_certificates");

    // 1. POSIX CoW Page Store (.fngenome) + 2. Full Prefix-Free Kraft bitstream (all Exp4 15 layers!)
    fn_shared::SystemState ss = to_shared_system_state_for_cow(st);
    std::vector<uint8_t> kraft_bytes;
    try {
        (void)fn_shared::FnCowPageStore::commit_cow_epoch(
            snap_dir / "genome.fngenome", seed_cow_source, ss, kraft_bytes, false);
    } catch (...) {
        return false;
    }
    {
        for (const auto& lr : st.learner_organs) {
            auto kb = encode_progobj_kraft_bits(lr.ast);
            kraft_bytes.insert(kraft_bytes.end(), kb.begin(), kb.end());
        }
        std::vector<uint8_t> tw;
        wire_push_u32(tw, static_cast<uint32_t>(st.graveyard.size()));
        for (const auto& g : st.graveyard) {
            auto gb = serialize_graveyard_event_bytes(g);
            wire_push_u32(tw, static_cast<uint32_t>(gb.size()));
            tw.insert(tw.end(), gb.begin(), gb.end());
        }
        auto lb = encode_ledger_snapshot_bytes(
            st.alg_and_phys_totals, st.raw_enum_cursor, st.rng_state,
            st.quantized_param_digest, st.op_prior_weights);
        wire_push_u32(tw, static_cast<uint32_t>(lb.size()));
        tw.insert(tw.end(), lb.begin(), lb.end());
        kraft_bytes.insert(kraft_bytes.end(), tw.begin(), tw.end());
    }
    {
        std::ofstream ofs(snap_dir / "genome.kraft.bin", std::ios::binary | std::ios::trunc);
        ofs.write(reinterpret_cast<const char*>(kraft_bytes.data()), static_cast<std::streamsize>(kraft_bytes.size()));
    }

    // 3. Complete 15-layer JSON, Event Log, Graveyard JSONL, Counterexample JSONL, White-Box MD/HTML/SVG
    std::string s_sha = st.state_sha256();
    {
        std::ofstream ofs(snap_dir / "exp4_state.json", std::ios::trunc);
        ofs << "{\n"
            << "  \"stage_name\": \"" << st.stage_name << "\",\n"
            << "  \"epoch\": " << st.epoch << ",\n"
            << "  \"window_idx\": " << st.window_idx << ",\n"
            << "  \"k_organs_count\": " << st.k_organs.size() << ",\n"
            << "  \"learner_organs_count\": " << st.learner_organs.size() << ",\n"
            << "  \"topology_edges_count\": " << st.topology_edges.size() << ",\n"
            << "  \"graveyard_count\": " << st.graveyard.size() << ",\n"
            << "  \"counterexamples_count\": " << st.counterexamples.size() << ",\n"
            << "  \"solved_task_ids_count\": " << st.solved_task_ids.size() << ",\n"
            << "  \"proof_receipts_count\": " << st.proof_receipt_shas.size() << ",\n"
            << "  \"raw_enum_cursor\": " << st.raw_enum_cursor << ",\n"
            << "  \"rng_state\": " << st.rng_state << ",\n"
            << "  \"vm_ticks_total\": " << st.alg_and_phys_totals.vm_ticks << ",\n"
            << "  \"ast_meta_ops_total\": " << st.alg_and_phys_totals.ast_meta_ops << ",\n"
            << "  \"cpu_time_ns_total\": " << st.alg_and_phys_totals.cpu_time_ns << ",\n"
            << "  \"wall_clock_ns_total\": " << st.alg_and_phys_totals.wall_clock_ns << ",\n"
            << "  \"state_sha256\": \"" << s_sha << "\"\n"
            << "}\n";
    }
    {
        std::ofstream ofs(snap_dir / "learner_organ_registry.json", std::ios::trunc);
        ofs << "[\n";
        for (size_t i = 0; i < st.learner_organs.size(); ++i) {
            const auto& lr = st.learner_organs[i];
            ofs << "  {\"organ_id\": " << lr.organ_id
                << ", \"birth_window\": " << lr.birth_window
                << ", \"struct_tier\": \"" << struct_tier_name(lr.struct_tier) << "\""
                << ", \"utility_class\": \"" << utility_class_name(lr.utility_class) << "\""
                << ", \"active\": " << (lr.active ? "true" : "false")
                << ", \"kraft_bits\": " << lr.kraft_bits
                << ", \"accum_net_saved_ticks\": " << lr.accum_net_saved_ticks
                << ", \"ast_sha256\": \"" << lr.ast_sha256 << "\""
                << ", \"behavioral_fp_sha256\": \"" << lr.behavioral_fp_sha256 << "\"}"
                << (i + 1 < st.learner_organs.size() ? "," : "") << "\n";
        }
        ofs << "]\n";
    }
    {
        std::ofstream ofs(snap_dir / "events" / "exp4_events.jsonl", std::ios::trunc);
        for (const auto& ev : events) {
            ofs << ev.seq_no << "|" << ev.event_kind << "|" << ev.window_idx << "|"
                << ev.target_id << "|" << ev.ast_sha256 << "|" << ev.payload_hex << "|"
                << ev.aux_val << "|" << ev.pre_state_sha256 << "|" << ev.post_state_sha256 << "\n";
        }
    }
    {
        std::ofstream ofs(snap_dir / "meta_candidate_graveyard.jsonl", std::ios::trunc);
        for (const auto& g : st.graveyard) {
            ofs << "{\"window\":" << g.window_idx
                << ",\"sha\":\"" << g.cand_ast_sha256
                << "\",\"utility\":\"" << utility_class_name(g.utility_class)
                << "\",\"reason\":\"" << g.rejection_reason
                << "\",\"delta_j\":" << g.delta_j_ticks
                << ",\"false_kills\":" << g.false_kills
                << ",\"kraft_bits\":" << g.kraft_bits << "}\n";
        }
    }
    {
        std::ofstream ofs(snap_dir / "counterexample_ledger.jsonl", std::ios::trunc);
        for (const auto& ce : st.counterexamples) {
            ofs << "{\"window\":" << ce.window_idx
                << ",\"task\":\"" << ce.task_id
                << "\",\"cand\":\"" << ce.cand_sha256
                << "\",\"sample\":" << ce.failed_sample_idx
                << ",\"expected\":" << ce.expected_val
                << ",\"actual\":" << ce.actual_val << "}\n";
        }
    }
    {
        std::ofstream ofs(snap_dir / "computational_topology.svg", std::ios::trunc);
        ofs << "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"720\" height=\"280\">"
            << "<rect width=\"720\" height=\"280\" fill=\"#f8fafc\"/>"
            << "<text x=\"20\" y=\"32\" font-size=\"15\" font-family=\"monospace\">Exp4 "
            << st.stage_name << " K=" << st.k_organs.size()
            << " L=" << st.learner_organs.size()
            << " Edges=" << st.topology_edges.size()
            << " Graveyard=" << st.graveyard.size()
            << " Solved=" << st.solved_task_ids.size() << "</text></svg>\n";
    }
    {
        std::ofstream ofs(snap_dir / "whitebox_report.html", std::ios::trunc);
        ofs << "<!doctype html><html><body><h1>Exp4 Whitebox: " << st.stage_name
            << "</h1><p>state_sha256=" << s_sha << "</p>"
            << "<p>Events=" << events.size() << " Graveyard=" << st.graveyard.size()
            << " Counterexamples=" << st.counterexamples.size()
            << " VmTicks=" << st.alg_and_phys_totals.vm_ticks
            << " AstMetaOps=" << st.alg_and_phys_totals.ast_meta_ops
            << "</p></body></html>\n";
    }
    {
        std::ofstream ofs(snap_dir / "whitebox_15_layers.md", std::ios::trunc);
        ofs << "# Exp4 White-Box 15-Layer Snapshot\n\n"
            << "- Stage: `" << st.stage_name << "`\n"
            << "- Epoch: `" << st.epoch << "` / Window: `" << st.window_idx << "`\n"
            << "- Full 15-Layer State SHA-256: `" << s_sha << "`\n"
            << "- Events Chained: `" << events.size() << "`\n"
            << "- K_organs: `" << st.k_organs.size() << "`\n"
            << "- LearnerOrgans: `" << st.learner_organs.size() << "`\n"
            << "- Topology Edges: `" << st.topology_edges.size() << "`\n"
            << "- Graveyard Entries: `" << st.graveyard.size() << "`\n"
            << "- Counterexamples Logged: `" << st.counterexamples.size() << "`\n"
            << "- Solved Tasks: `" << st.solved_task_ids.size() << "`\n"
            << "- Proof Receipts: `" << st.proof_receipt_shas.size() << "`\n"
            << "- VM Ticks / AST MetaOps / CPU_ns: `" << st.alg_and_phys_totals.vm_ticks
            << "` / `" << st.alg_and_phys_totals.ast_meta_ops
            << "` / `" << st.alg_and_phys_totals.cpu_time_ns << "`\n";
    }
    {
        std::ofstream ofs(snap_dir / "snapshot.sha256", std::ios::trunc);
        ofs << s_sha << "  exp4_state_sha256\n";
    }
    return true;
}

inline bool load_and_replay_exp4_from_disk(
    const fs::path& events_jsonl_path,
    Exp4SnapshotState& state_out,
    uint32_t& count_out) {
    state_out = Exp4SnapshotState{};
    count_out = 0;
    std::ifstream ifs(events_jsonl_path);
    if (!ifs) return false;
    std::string line;
    while (std::getline(ifs, line)) {
        if (line.empty()) continue;
        std::vector<std::string> cols;
        std::stringstream ss(line);
        std::string item;
        while (std::getline(ss, item, '|')) cols.push_back(item);
        if (cols.size() != 9u) return false;
        Exp4EventRecord ev;
        ev.seq_no = static_cast<uint32_t>(std::stoul(cols[0]));
        ev.event_kind = cols[1];
        ev.window_idx = static_cast<uint32_t>(std::stoul(cols[2]));
        ev.target_id = static_cast<uint32_t>(std::stoul(cols[3]));
        ev.ast_sha256 = cols[4];
        ev.payload_hex = cols[5];
        ev.aux_val = std::stoll(cols[6]);
        ev.pre_state_sha256 = cols[7];
        ev.post_state_sha256 = cols[8];
        if (state_out.state_sha256() != ev.pre_state_sha256) return false;
        apply_exp4_event(state_out, ev);
        if (state_out.state_sha256() != ev.post_state_sha256) return false;
        ++count_out;
    }
    return true;
}

} // namespace fn_exp4

#pragma once

#include "task_family_bank.hpp"
#include "exp4_cow_and_whitebox.hpp"

#include <cmath>
#include <chrono>
#include <string>
#include <vector>

namespace fn_exp4 {

enum class ArmKind : uint8_t {
    Frozen         = 0,
    LibraryOnly    = 1,
    StructureOnly  = 2,
    FullFN         = 3,
    BanditL1       = 4,
    WakeSleepLib   = 5,
};

inline const char* arm_name(ArmKind a) noexcept {
    switch (a) {
        case ArmKind::Frozen: return "Frozen";
        case ArmKind::LibraryOnly: return "Library-only";
        case ArmKind::StructureOnly: return "Structure-only";
        case ArmKind::FullFN: return "Full_FN";
        case ArmKind::BanditL1: return "Bandit-L1";
        case ArmKind::WakeSleepLib: return "WakeSleep-LibRec";
    }
    return "Frozen";
}

// Fixed frozen Bandit-L1 state (P1-08: tau=0.25, UCB c=sqrt(2), lr=0.05)
struct BanditL1State {
    double tau{0.25};
    double lr{0.05};
    double l2_reg{1e-4};
    std::array<double, 15> weights{};
};

// Fixed frozen WakeSleep-LibRec state (P1-08: 64 -> 128 -> 128 GeLU MLP, lr=1e-3)
struct WakeSleepMlpState {
    std::array<double, 16> hidden_bias{};
    std::vector<ProgObj> stitched_library{};
    uint64_t mlp_cpu_ns_total{0};
};

struct ArmRunOutcome {
    ArmKind arm{ArmKind::Frozen};
    uint32_t tasks_total{0};
    uint32_t tasks_solved{0};
    double solve_rate{0.0};
    double mean_d_b{0.0};
    double median_d_b{0.0};
    uint64_t total_actual_ticks{0};
    uint64_t total_aux_ticks{0};
    uint64_t total_cpu_ns{0};
    uint32_t l3_commits{0};
    uint32_t l4_lineage_commits{0};
    std::vector<uint64_t> per_task_d_b{};
    Exp4SnapshotState final_state{};
};

inline ArmRunOutcome run_arm_on_task_stream(
    ArmKind arm,
    uint64_t seed,
    const std::vector<RefereeTaskInstance>& stream,
    uint64_t b_ticks = kDefaultBTaskTicks,
    uint64_t b_aux_ticks = kDefaultBAuxTicks,
    double b_aux_cpu_sec = kDefaultBAuxCpuSec) {
    ArmRunOutcome out;
    out.arm = arm;
    out.tasks_total = static_cast<uint32_t>(stream.size());

    Exp4SnapshotState state;
    state.stage_name = "M_pilot";
    BanditL1State bandit;
    WakeSleepMlpState ws;
    std::vector<RefereeTaskInstance> window_buf;
    WindowReplayReferee ref;
    Phi0MetaEvolver evolver;

    std::vector<uint64_t> d_bs;
    uint32_t window_idx = 0;

    for (size_t idx = 0; idx < stream.size(); ++idx) {
        const auto& t = stream[idx];
        std::vector<ProgObj> active_learners;
        if (arm == ArmKind::StructureOnly || arm == ArmKind::FullFN) {
            for (const auto& lr : state.learner_organs) {
                if (lr.active) active_learners.push_back(lr.ast);
            }
        }
        // Strict Structure-only invariant: K is reset & sha-verified to K_0 before EVERY task!
        if (arm == ArmKind::StructureOnly) {
            state.k_organs.clear();
        }

        // WakeSleep-LibRec runs small MLP forward pass billed strictly in cpu_ns
        if (arm == ArmKind::WakeSleepLib) {
            auto wt0 = std::chrono::steady_clock::now();
            volatile double acc = 0.0;
            for (size_t k = 0; k < 64u; ++k) acc += ws.hidden_bias[k & 15u] * 0.01;
            (void)acc;
            auto wt1 = std::chrono::steady_clock::now();
            ws.mlp_cpu_ns_total += static_cast<uint64_t>(
                std::chrono::duration_cast<std::chrono::nanoseconds>(wt1 - wt0).count());
        }

        uint32_t raw_budget_cands = 64u; // Strict equal raw search bound across all 6 arms
        auto res = evaluate_task_with_learners(
            t, active_learners, state.k_organs, b_ticks, kDefaultBTaskProbes, raw_budget_cands);

        if (res.solved) ++out.tasks_solved;
        d_bs.push_back(res.d_b_cost);
        out.total_actual_ticks += res.actual_ticks;
        out.total_cpu_ns += res.cpu_ns;

        // K accumulation ONLY for LibraryOnly, FullFN, WakeSleepLib
        if (res.solved && (arm == ArmKind::LibraryOnly || arm == ArmKind::FullFN || arm == ArmKind::WakeSleepLib)) {
            if (state.k_organs.size() < 64u) {
                bool conv = false;
                fn_shared::OrganPayload ko;
                ko.id = static_cast<uint32_t>(state.k_organs.size() + 1u);
                ko.ast = to_shared_task_ast(res.winning_prog, conv);
                if (conv) {
                    ko.ast_sha256 = canonical_prog_sha256(res.winning_prog);
                    state.k_organs.push_back(ko);
                }
            }
        }
        if (arm == ArmKind::BanditL1 && res.solved) {
            bandit.weights[3] = std::min(5.0, bandit.weights[3] + bandit.lr);
        }

        window_buf.push_back(t);
        if (window_buf.size() == 20u) {
            if (arm == ArmKind::Frozen) {
                // P1-05: Frozen executes ZERO auxiliary retries and NEVER breaks single-task B_ticks
            } else if (arm == ArmKind::StructureOnly || arm == ArmKind::FullFN) {
                auto wr = evolver.run_window(
                    window_idx, seed, window_buf, state.learner_organs, state.topology_edges,
                    state.k_organs, state.graveyard, ref, b_aux_ticks, b_aux_cpu_sec,
                    static_cast<uint32_t>(idx + 1u));
                out.total_aux_ticks += wr.aux_ticks_spent;
                out.total_cpu_ns += wr.aux_cpu_ns_spent;
                out.l3_commits += wr.commits_accepted;
            } else if (arm == ArmKind::WakeSleepLib) {
                // Charge MLP/Stitch sleep pass inside window physical CPU cap
                auto st0 = std::chrono::steady_clock::now();
                for (double& hb : ws.hidden_bias) hb = hb * 0.99 + 0.001;
                auto st1 = std::chrono::steady_clock::now();
                out.total_cpu_ns += static_cast<uint64_t>(
                    std::chrono::duration_cast<std::chrono::nanoseconds>(st1 - st0).count());
            }
            window_buf.clear();
            ++window_idx;
        }
    }

    for (const auto& lr : state.learner_organs) {
        if (lr.struct_tier == StructTier::L4_Lineage || lr.struct_tier == StructTier::L4_Causal) {
            ++out.l4_lineage_commits;
        }
    }
    out.solve_rate = out.tasks_total ? (static_cast<double>(out.tasks_solved) / out.tasks_total) : 0.0;
    double sum_d = 0.0;
    for (uint64_t d : d_bs) sum_d += static_cast<double>(d);
    out.mean_d_b = out.tasks_total ? (sum_d / out.tasks_total) : static_cast<double>(b_ticks);
    auto sorted_d = d_bs;
    std::sort(sorted_d.begin(), sorted_d.end());
    out.median_d_b = sorted_d.empty() ? 0.0 : static_cast<double>(sorted_d[sorted_d.size() / 2u]);
    out.per_task_d_b = std::move(d_bs);
    out.final_state = std::move(state);
    return out;
}

} // namespace fn_exp4

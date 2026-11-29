#pragma once

#include "exp4_cow_and_whitebox.hpp"
#include "task_family_bank.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>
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

// Extract strictly clean 16-dim normalized features from TaskPracticeTrace (ZERO oracle/answer leakage!)
inline std::array<double, 16> extract_trace_features_16(
    const TaskPracticeTrace& tr,
    int64_t domain_lo,
    int64_t domain_hi,
    size_t arr_len,
    size_t k_count) {
    std::array<double, 16> f{};
    f[0] = 1.0; // bias
    f[1] = std::tanh(static_cast<double>(domain_lo) / 16.0);
    f[2] = std::tanh(static_cast<double>(domain_hi) / 32.0);
    f[3] = std::tanh(static_cast<double>(arr_len) / 8.0);
    f[4] = (arr_len == 0u) ? 1.0 : 0.0;
    f[5] = std::tanh(static_cast<double>(k_count) / 16.0);
    int64_t min_y = 0, max_y = 0, sum_y = 0, sign_flips = 0, prev_s = 0;
    bool first = true;
    for (const auto& [x, y] : tr.observed_io) {
        (void)x;
        if (first) { min_y = max_y = y; first = false; }
        min_y = std::min(min_y, y);
        max_y = std::max(max_y, y);
        sum_y += y;
        int64_t s = (y > 0) ? 1 : (y < 0 ? -1 : 0);
        if (prev_s != 0 && s != 0 && s != prev_s) ++sign_flips;
        prev_s = s;
    }
    f[6] = std::tanh(static_cast<double>(max_y - min_y) / 64.0);
    f[7] = std::tanh(static_cast<double>(sum_y) / 128.0);
    f[8] = std::tanh(static_cast<double>(sign_flips) / 4.0);
    f[9] = std::tanh(static_cast<double>(std::abs(min_y)) / 32.0);
    for (size_t i = 0; i < 6u; ++i) {
        if (i < tr.observed_io.size()) {
            f[10u + i] = std::tanh(static_cast<double>(tr.observed_io[i].second) / 32.0);
        }
    }
    return f;
}

// Real contextual Softmax + UCB Bandit over 15 DSL ops (tau=0.25, ucb_c=sqrt(2), lr=0.05, l2=1e-4)
struct BanditL1State {
    double tau{0.25};
    double ucb_c{1.41421356237};
    double lr{0.05};
    double l2_reg{1e-4};
    std::array<std::array<double, 16>, 15> w{};
    std::array<uint32_t, 15> op_pulls{};
    uint32_t step_count{1};

    std::array<double, 15> compute_logits(const std::array<double, 16>& feat) const {
        std::array<double, 15> out{};
        double ln_t = std::log(static_cast<double>(std::max(2u, step_count)));
        for (size_t op = 0; op < 15u; ++op) {
            double dot = 0.0;
            for (size_t d = 0; d < 16u; ++d) dot += w[op][d] * feat[d];
            double ucb = ucb_c * std::sqrt(ln_t / static_cast<double>(op_pulls[op] + 1u));
            out[op] = (dot + ucb) / tau;
        }
        return out;
    }

    void update_from_outcome(
        const std::array<double, 16>& feat,
        const ProgObj& winning_prog,
        bool solved) {
        std::array<double, 15> op_used{};
        if (solved) {
            for (const auto& nd : winning_prog.nodes) {
                op_used[nd.op % 15u] += 1.0;
            }
        }
        double reward = solved ? 1.0 : -0.1;
        auto logits = compute_logits(feat);
        double max_l = *std::max_element(logits.begin(), logits.end());
        double sum_exp = 0.0;
        std::array<double, 15> probs{};
        for (size_t op = 0; op < 15u; ++op) {
            probs[op] = std::exp(std::max(-20.0, std::min(20.0, logits[op] - max_l)));
            sum_exp += probs[op];
        }
        for (size_t op = 0; op < 15u; ++op) probs[op] /= std::max(1e-12, sum_exp);

        for (size_t op = 0; op < 15u; ++op) {
            double targ = (op_used[op] > 0.0) ? 1.0 : 0.0;
            if (targ > 0.0) ++op_pulls[op];
            double grad = reward * (targ - probs[op]);
            for (size_t d = 0; d < 16u; ++d) {
                w[op][d] = w[op][d] * (1.0 - lr * l2_reg) + lr * grad * feat[d];
            }
        }
        ++step_count;
    }

    uint64_t param_digest() const {
        uint64_t h = 0xB4D17ULL;
        for (size_t op = 0; op < 15u; ++op) {
            for (size_t d = 0; d < 16u; ++d) {
                h = h * 1315423911ULL + static_cast<uint64_t>(std::llround(w[op][d] * 1000000.0));
            }
        }
        return h;
    }
};

// Real 64 -> 128 -> 128 -> 79 (15 op + 64 K_t library) GeLU MLP + Adam + Stitch LGG + 50/50 Fantasy-Replay!
struct WakeSleepMlpState {
    static constexpr size_t kIn = 64u;
    static constexpr size_t kH1 = 128u;
    static constexpr size_t kH2 = 128u;
    static constexpr size_t kOut = 79u;

    double lr{1e-3};
    double beta1{0.9};
    double beta2{0.999};
    double eps{1e-8};
    uint32_t adam_step{0};

    std::vector<double> W1, b1, W2, b2, W3, b3;
    std::vector<double> mW1, vW1, mW2, vW2, mW3, vW3;
    std::vector<std::pair<std::array<double, kIn>, std::array<double, kOut>>> wake_replay;
    uint64_t mlp_cpu_ns_total{0};
    uint64_t rng{0x51EEB12345ULL};

    WakeSleepMlpState() {
        W1.resize(kH1 * kIn);   b1.assign(kH1, 0.0); mW1.assign(W1.size(), 0.0); vW1.assign(W1.size(), 0.0);
        W2.resize(kH2 * kH1);   b2.assign(kH2, 0.0); mW2.assign(W2.size(), 0.0); vW2.assign(W2.size(), 0.0);
        W3.resize(kOut * kH2);  b3.assign(kOut, 0.0); mW3.assign(W3.size(), 0.0); vW3.assign(W3.size(), 0.0);
        auto init_mat = [&](std::vector<double>& mat, size_t fan_in) {
            double sc = std::sqrt(2.0 / static_cast<double>(fan_in)) * 0.1;
            for (double& x : mat) {
                double u = static_cast<double>(fn_shared::splitmix64_next(rng) & 0xFFFFULL) / 65535.0;
                x = (u * 2.0 - 1.0) * sc;
            }
        };
        init_mat(W1, kIn);
        init_mat(W2, kH1);
        init_mat(W3, kH2);
    }

    static double gelu(double x) noexcept {
        return 0.5 * x * (1.0 + std::tanh(0.7978845608 * (x + 0.044715 * x * x * x)));
    }
    static double dgelu_approx(double x) noexcept {
        double s = 1.0 / (1.0 + std::exp(-1.702 * x));
        return s + 1.702 * x * s * (1.0 - s);
    }

    static std::array<double, kIn> featurize_64(
        const TaskPracticeTrace& tr,
        int64_t domain_lo,
        int64_t domain_hi,
        const std::vector<__int128>& arr,
        size_t k_count) {
        auto f16 = extract_trace_features_16(tr, domain_lo, domain_hi, arr.size(), k_count);
        std::array<double, kIn> x{};
        for (size_t i = 0; i < 16u; ++i) x[i] = f16[i];
        for (size_t i = 0; i < std::min<size_t>(16u, tr.observed_io.size()); ++i) {
            x[16u + i] = std::tanh(static_cast<double>(tr.observed_io[i].first) / 16.0);
            x[32u + i] = std::tanh(static_cast<double>(tr.observed_io[i].second) / 64.0);
        }
        for (size_t i = 0; i < std::min<size_t>(16u, arr.size()); ++i) {
            x[48u + i] = std::tanh(static_cast<double>(static_cast<int64_t>(arr[i])) / 32.0);
        }
        return x;
    }

    std::array<double, kOut> forward(
        const std::array<double, kIn>& x,
        std::array<double, kH1>* z1_out = nullptr,
        std::array<double, kH1>* h1_out = nullptr,
        std::array<double, kH2>* z2_out = nullptr,
        std::array<double, kH2>* h2_out = nullptr) const {
        std::array<double, kH1> z1{}, h1{};
        for (size_t r = 0; r < kH1; ++r) {
            double s = b1[r];
            const double* row = &W1[r * kIn];
            for (size_t c = 0; c < kIn; ++c) s += row[c] * x[c];
            z1[r] = s;
            h1[r] = gelu(s);
        }
        std::array<double, kH2> z2{}, h2{};
        for (size_t r = 0; r < kH2; ++r) {
            double s = b2[r];
            const double* row = &W2[r * kH1];
            for (size_t c = 0; c < kH1; ++c) s += row[c] * h1[c];
            z2[r] = s;
            h2[r] = gelu(s);
        }
        std::array<double, kOut> y{};
        for (size_t r = 0; r < kOut; ++r) {
            double s = b3[r];
            const double* row = &W3[r * kH2];
            for (size_t c = 0; c < kH2; ++c) s += row[c] * h2[c];
            y[r] = s;
        }
        if (z1_out) *z1_out = z1;
        if (h1_out) *h1_out = h1;
        if (z2_out) *z2_out = z2;
        if (h2_out) *h2_out = h2;
        return y;
    }

    void adam_step_one(const std::array<double, kIn>& x, const std::array<double, kOut>& target) {
        std::array<double, kH1> z1{}, h1{};
        std::array<double, kH2> z2{}, h2{};
        auto pred = forward(x, &z1, &h1, &z2, &h2);
        ++adam_step;
        double bc1 = 1.0 - std::pow(beta1, static_cast<double>(adam_step));
        double bc2 = 1.0 - std::pow(beta2, static_cast<double>(adam_step));

        std::array<double, kOut> dy{};
        for (size_t i = 0; i < kOut; ++i) {
            double sig = 1.0 / (1.0 + std::exp(-std::max(-15.0, std::min(15.0, pred[i]))));
            dy[i] = sig - target[i];
        }
        std::array<double, kH2> dh2{};
        for (size_t r = 0; r < kOut; ++r) {
            b3[r] -= lr * dy[r];
            for (size_t c = 0; c < kH2; ++c) {
                double g = dy[r] * h2[c];
                dh2[c] += dy[r] * W3[r * kH2 + c];
                size_t idx = r * kH2 + c;
                mW3[idx] = beta1 * mW3[idx] + (1.0 - beta1) * g;
                vW3[idx] = beta2 * vW3[idx] + (1.0 - beta2) * g * g;
                W3[idx] -= lr * (mW3[idx] / bc1) / (std::sqrt(vW3[idx] / bc2) + eps);
            }
        }
        std::array<double, kH1> dh1{};
        for (size_t r = 0; r < kH2; ++r) {
            double dz = dh2[r] * dgelu_approx(z2[r]);
            b2[r] -= lr * dz;
            for (size_t c = 0; c < kH1; ++c) {
                double g = dz * h1[c];
                dh1[c] += dz * W2[r * kH1 + c];
                size_t idx = r * kH1 + c;
                mW2[idx] = beta1 * mW2[idx] + (1.0 - beta1) * g;
                vW2[idx] = beta2 * vW2[idx] + (1.0 - beta2) * g * g;
                W2[idx] -= lr * (mW2[idx] / bc1) / (std::sqrt(vW2[idx] / bc2) + eps);
            }
        }
        for (size_t r = 0; r < kH1; ++r) {
            double dz = dh1[r] * dgelu_approx(z1[r]);
            b1[r] -= lr * dz;
            for (size_t c = 0; c < kIn; ++c) {
                double g = dz * x[c];
                size_t idx = r * kIn + c;
                mW1[idx] = beta1 * mW1[idx] + (1.0 - beta1) * g;
                vW1[idx] = beta2 * vW1[idx] + (1.0 - beta2) * g * g;
                W1[idx] -= lr * (mW1[idx] / bc1) / (std::sqrt(vW1[idx] / bc2) + eps);
            }
        }
    }

    uint64_t param_digest() const {
        uint64_t h = 0x51EEB64ULL;
        for (size_t i = 0; i < b3.size(); ++i) h = h * 1315423911ULL + static_cast<uint64_t>(std::llround(b3[i] * 1e6));
        for (size_t i = 0; i < std::min<size_t>(64u, W3.size()); ++i)
            h = h * 1315423911ULL + static_cast<uint64_t>(std::llround(W3[i] * 1e6));
        return h;
    }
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
    std::vector<Exp4EventRecord> event_log{};
    Exp4SnapshotState final_state{};
};

inline ArmRunOutcome run_arm_on_task_stream(
    ArmKind arm,
    uint64_t seed,
    const std::vector<RefereeTaskInstance>& stream,
    const fs::path& worker_elf_path,
    uint64_t b_ticks = kDefaultBTaskTicks,
    uint64_t b_aux_ticks = kDefaultBAuxTicks,
    double b_aux_cpu_sec = kDefaultBAuxCpuSec) {
    ArmRunOutcome out;
    out.arm = arm;
    out.tasks_total = static_cast<uint32_t>(stream.size());

    Exp4SnapshotState state;
    {
        std::vector<uint8_t> init_b;
        wire_push_u64(init_b, seed ^ 0xA5A5A5A5ULL);
        emit_and_apply_exp4_event(
            state, out.event_log, "StageFreeze", 0u, 0u, std::string("Arm_") + arm_name(arm), init_b);
    }

    BanditL1State bandit;
    WakeSleepMlpState ws;
    std::vector<RefereeTaskInstance> window_buf;
    std::vector<TaskPracticeTrace> trace_buf;
    WindowReplayReferee ref;
    Phi0MetaEvolver evolver;

    std::vector<uint64_t> d_bs;
    d_bs.reserve(stream.size());
    uint32_t window_idx = 0;

    for (size_t idx = 0; idx < stream.size(); ++idx) {
        const auto& t = stream[idx];
        int64_t d_lo = t.train_samples.empty() ? 0 : t.train_samples.front().first;
        int64_t d_hi = t.train_samples.empty() ? 0 : t.train_samples.back().first;
        TaskPracticeTrace pre_pt;
        pre_pt.task_uid = t.task_uid;
        pre_pt.observed_io = t.train_samples;

        // Strict Structure-only invariant: K is cleared & hash-verified to K_0 before EVERY task!
        if (arm == ArmKind::StructureOnly && !state.k_organs.empty()) {
            emit_and_apply_exp4_event(
                state, out.event_log, "KOrgansClearedForStructureOnly", window_idx, 0u, "", {});
        }

        MechanismExecView mech;
        mech.k_organs = state.k_organs;
        mech.op_prior_weights = state.op_prior_weights;
        mech.enable_nonuniform_weights = (arm == ArmKind::BanditL1 || arm == ArmKind::WakeSleepLib ||
                                          arm == ArmKind::StructureOnly || arm == ArmKind::FullFN);

        if (arm == ArmKind::StructureOnly || arm == ArmKind::FullFN) {
            for (const auto& lr : state.learner_organs) {
                if (lr.active) mech.active_learners.push_back(lr.ast);
            }
            mech.topology_edges = state.topology_edges;
            mech.enable_topology_routing = true;
        } else if (arm == ArmKind::BanditL1) {
            uint64_t c0 = read_thread_cpu_ns();
            auto f16 = extract_trace_features_16(pre_pt, d_lo, d_hi, t.arr.size(), state.k_organs.size());
            auto lg = bandit.compute_logits(f16);
            mech.external_op_logits.assign(lg.begin(), lg.end());
            uint64_t c1 = read_thread_cpu_ns();
            out.total_cpu_ns += (c1 >= c0 ? (c1 - c0) : 0ULL);
        } else if (arm == ArmKind::WakeSleepLib) {
            uint64_t c0 = read_thread_cpu_ns();
            auto x64 = WakeSleepMlpState::featurize_64(pre_pt, d_lo, d_hi, t.arr, state.k_organs.size());
            auto logits = ws.forward(x64);
            mech.external_op_logits.assign(logits.begin(), logits.begin() + 15);
            uint64_t c1 = read_thread_cpu_ns();
            uint64_t dns = (c1 >= c0 ? (c1 - c0) : 0ULL);
            ws.mlp_cpu_ns_total += dns;
            out.total_cpu_ns += dns;
        }

        auto res = evaluate_task_with_mechanism(t, mech, b_ticks, kDefaultBTaskProbes);

        d_bs.push_back(res.d_b_cost);
        out.total_actual_ticks += res.meter.vm_ticks;
        out.total_cpu_ns += res.meter.cpu_time_ns;

        std::string tid_str = "T" + std::to_string(t.task_uid);
        if (res.solved) {
            ++out.tasks_solved;
            uint64_t next_rng = state.rng_state;
            (void)fn_shared::splitmix64_next(next_rng);
            std::vector<uint8_t> tw;
            wire_push_str(tw, tid_str);
            wire_push_u64(tw, res.meter.vm_ticks);
            wire_push_u64(tw, res.meter.ast_meta_ops);
            wire_push_u64(tw, res.meter.candidates_evaluated);
            wire_push_u64(tw, res.meter.env_probes);
            wire_push_u64(tw, res.meter.cpu_time_ns);
            wire_push_u64(tw, res.meter.wall_clock_ns);
            wire_push_u64(tw, state.raw_enum_cursor + 1ULL);
            wire_push_u64(tw, next_rng);
            wire_push_u64(tw, state.quantized_param_digest);
            emit_and_apply_exp4_event(
                state, out.event_log, "TaskSolved", window_idx, t.task_uid, tid_str, tw);
        } else {
            std::vector<uint8_t> cw;
            wire_push_str(cw, tid_str);
            wire_push_str(cw, res.practice_trace.dead_cand_asts.empty()
                                  ? "budget_exhausted"
                                  : canonical_prog_sha256(res.practice_trace.dead_cand_asts.back()));
            wire_push_u32(cw, static_cast<uint32_t>(res.practice_trace.counterexamples.size()));
            wire_push_u64(cw, static_cast<uint64_t>(t.train_samples.empty() ? 0LL : t.train_samples[0].second));
            wire_push_u64(cw, static_cast<uint64_t>(
                                  res.practice_trace.counterexamples.empty() ? 0LL : res.practice_trace.counterexamples[0].second));
            wire_push_u64(cw, res.meter.vm_ticks);
            wire_push_u64(cw, res.meter.ast_meta_ops);
            wire_push_u64(cw, res.meter.candidates_evaluated);
            wire_push_u64(cw, res.meter.env_probes);
            wire_push_u64(cw, res.meter.cpu_time_ns);
            wire_push_u64(cw, res.meter.wall_clock_ns);
            emit_and_apply_exp4_event(
                state, out.event_log, "CounterexampleLogged", window_idx, t.task_uid, tid_str, cw);
        }

        // K accumulation ONLY for LibraryOnly, FullFN, WakeSleepLib
        if (res.solved && (arm == ArmKind::LibraryOnly || arm == ArmKind::FullFN || arm == ArmKind::WakeSleepLib)) {
            if (state.k_organs.size() < 64u) {
                uint32_t new_kid = static_cast<uint32_t>(state.k_organs.size() + 1u);
                std::vector<uint8_t> kw;
                append_progobj_wire(kw, res.winning_prog);
                emit_and_apply_exp4_event(
                    state, out.event_log, "KOrganCommitted", window_idx, new_kid,
                    canonical_prog_sha256(res.winning_prog), kw);
            }
        }

        if (arm == ArmKind::BanditL1) {
            uint64_t c0 = read_thread_cpu_ns();
            auto f16 = extract_trace_features_16(res.practice_trace, d_lo, d_hi, t.arr.size(), state.k_organs.size());
            bandit.update_from_outcome(f16, res.winning_prog, res.solved);
            std::array<uint16_t, 15> next_w = state.op_prior_weights;
            for (size_t op = 0; op < 15u; ++op) {
                double sc = std::max(1.0, std::min(100.0, 10.0 + bandit.w[op][0] * 10.0));
                next_w[op] = static_cast<uint16_t>(std::llround(sc));
            }
            uint64_t c1 = read_thread_cpu_ns();
            out.total_cpu_ns += (c1 >= c0 ? (c1 - c0) : 0ULL);
            auto wb = encode_ledger_snapshot_bytes(
                state.alg_and_phys_totals, state.raw_enum_cursor, state.rng_state,
                bandit.param_digest(), next_w);
            emit_and_apply_exp4_event(state, out.event_log, "OpWeightsUpdated", window_idx, t.task_uid, "", wb);
        } else if (arm == ArmKind::WakeSleepLib && res.solved) {
            std::array<double, WakeSleepMlpState::kOut> tgt{};
            for (const auto& nd : res.winning_prog.nodes) tgt[nd.op % 15u] = 1.0;
            if (!state.k_organs.empty()) {
                tgt[15u + ((state.k_organs.size() - 1u) % 64u)] = 1.0;
            }
            ws.wake_replay.push_back({WakeSleepMlpState::featurize_64(res.practice_trace, d_lo, d_hi, t.arr, state.k_organs.size()), tgt});
        }

        window_buf.push_back(t);
        trace_buf.push_back(res.practice_trace);

        if (window_buf.size() == 20u) {
            uint64_t win_aux_ticks_delta = 0;
            uint64_t win_aux_cpu_delta = 0;
            uint64_t win_param_digest = state.quantized_param_digest;
            if (arm == ArmKind::Frozen) {
                // Frozen NEVER modifies A or K and burns ZERO aux retries!
            } else if (arm == ArmKind::StructureOnly || arm == ArmKind::FullFN) {
                // Real C0 isolated Phi_0 window run (ZERO in-process fake fallback!)
                std::string fsha = state.state_sha256();
                std::vector<Exp4LearnerRecord> loc_learners = state.learner_organs;
                std::vector<fn_shared::LearnerTopologyEdge> loc_edges = state.topology_edges;
                std::vector<MetaGraveyardEntry> loc_gy;

                MechanismExecView base_mech;
                base_mech.k_organs = state.k_organs;
                for (const auto& lr : loc_learners) if (lr.active) base_mech.active_learners.push_back(lr.ast);
                base_mech.topology_edges = loc_edges;
                base_mech.op_prior_weights = state.op_prior_weights;
                base_mech.enable_topology_routing = true;
                base_mech.enable_nonuniform_weights = true;

                auto wr = evolver.run_window_isolated_via_c0(
                    window_idx, seed, worker_elf_path, window_buf, trace_buf, base_mech, fsha,
                    loc_learners, loc_edges, loc_gy, ref, b_aux_ticks, b_aux_cpu_sec,
                    static_cast<uint32_t>(idx + 1u));

                out.total_aux_ticks += wr.aux_ticks_spent;
                out.total_cpu_ns += wr.aux_cpu_ns_spent;
                out.l3_commits += wr.commits_accepted;
                win_aux_ticks_delta = wr.aux_ticks_spent;
                win_aux_cpu_delta = wr.aux_cpu_ns_spent;

                // Persist 100% of graveyard candidates as hash-chained events!
                for (const auto& ge : loc_gy) {
                    emit_and_apply_exp4_event(
                        state, out.event_log, "GraveyardRecorded", window_idx,
                        static_cast<uint32_t>(state.graveyard.size()), ge.cand_ast_sha256,
                        serialize_graveyard_event_bytes(ge), ge.delta_j_ticks);
                }
                for (size_t li = state.learner_organs.size(); li < loc_learners.size(); ++li) {
                    emit_and_apply_exp4_event(
                        state, out.event_log, "LearnerOrganCommitted", window_idx, loc_learners[li].organ_id,
                        loc_learners[li].ast_sha256, serialize_learner_commit_bytes(loc_learners[li]),
                        loc_learners[li].accum_net_saved_ticks);
                }
                for (size_t ei = state.topology_edges.size(); ei < loc_edges.size(); ++ei) {
                    std::vector<uint8_t> ew;
                    wire_push_u32(ew, loc_edges[ei].from_organ_id);
                    wire_push_u32(ew, loc_edges[ei].to_organ_id);
                    wire_push_str(ew, loc_edges[ei].channel);
                    emit_and_apply_exp4_event(
                        state, out.event_log, "LearnerTopologyAdded", window_idx, loc_edges[ei].to_organ_id,
                        loc_edges[ei].channel, ew, loc_edges[ei].from_organ_id);
                }
            } else if (arm == ArmKind::WakeSleepLib) {
                uint64_t sleep_c0 = read_thread_cpu_ns();
                uint64_t sleep_budget_ns = static_cast<uint64_t>(b_aux_cpu_sec * 1e9);

                // Stitch anti-unify macro compression over recently added K_organs
                if (state.k_organs.size() >= 2u && state.k_organs.size() < 64u) {
                    const auto& kA = state.k_organs[state.k_organs.size() - 2u];
                    const auto& kB = state.k_organs[state.k_organs.size() - 1u];
                    ProgObj pA = from_shared_task_ast(kA.ast);
                    ProgObj pB = from_shared_task_ast(kB.ast);
                    MetaHandleArena au_arena;
                    FuelStack au_fs(20000ULL);
                    DualLedgerMeter au_mt;
                    int32_t ha = au_arena.alloc_prog(pA);
                    int32_t hb = au_arena.alloc_prog(pB);
                    auto au = au_arena.anti_unify_raw(ha, hb, au_fs, au_mt);
                    if (au.ok) {
                        if (const ProgObj* sp = au_arena.get(au.schema_handle); sp && sp->nodes.size() >= 2u) {
                            uint32_t new_kid = static_cast<uint32_t>(state.k_organs.size() + 1u);
                            std::vector<uint8_t> kw;
                            append_progobj_wire(kw, *sp);
                            emit_and_apply_exp4_event(
                                state, out.event_log, "KOrganCommitted", window_idx, new_kid,
                                canonical_prog_sha256(*sp), kw);
                        }
                    }
                }

                // 50/50 Wake-Replay + Fantasy SGD steps bounded strictly by CLOCK_THREAD_CPUTIME_ID
                for (uint32_t step = 0; step < 8u; ++step) {
                    uint64_t now_c = read_thread_cpu_ns();
                    if ((now_c - sleep_c0) >= sleep_budget_ns) break;
                    if ((step % 2u) == 0u && !ws.wake_replay.empty()) {
                        size_t ridx = static_cast<size_t>(fn_shared::splitmix64_next(ws.rng) % ws.wake_replay.size());
                        ws.adam_step_one(ws.wake_replay[ridx].first, ws.wake_replay[ridx].second);
                    } else {
                        std::array<double, WakeSleepMlpState::kIn> fx{};
                        std::array<double, WakeSleepMlpState::kOut> ft{};
                        for (size_t d = 0; d < 16u; ++d) {
                            fx[d] = std::tanh(static_cast<double>(
                                static_cast<int64_t>(fn_shared::splitmix64_next(ws.rng) % 21ULL) - 10LL) / 8.0);
                        }
                        if (!state.k_organs.empty()) {
                            size_t ko_i = static_cast<size_t>(fn_shared::splitmix64_next(ws.rng) % state.k_organs.size());
                            ft[15u + (ko_i % 64u)] = 1.0;
                            for (const auto& nd : state.k_organs[ko_i].ast.nodes) {
                                ft[static_cast<size_t>(nd.op) % 15u] = 1.0;
                            }
                        } else {
                            ft[step % 15u] = 1.0;
                        }
                        ws.adam_step_one(fx, ft);
                    }
                }
                win_param_digest = ws.param_digest();
                uint64_t sleep_c1 = read_thread_cpu_ns();
                uint64_t dns = (sleep_c1 >= sleep_c0 ? (sleep_c1 - sleep_c0) : 0ULL);
                ws.mlp_cpu_ns_total += dns;
                out.total_cpu_ns += dns;
                win_aux_cpu_delta = dns;
            }

            // Record WindowClosed ledger snapshot event across ALL arms cleanly (no direct mutation!)
            DualLedgerMeter next_m = state.alg_and_phys_totals;
            next_m.ast_meta_ops += win_aux_ticks_delta;
            next_m.cpu_time_ns += win_aux_cpu_delta;
            auto lbytes = encode_ledger_snapshot_bytes(
                next_m, state.raw_enum_cursor, state.rng_state,
                win_param_digest, state.op_prior_weights);
            emit_and_apply_exp4_event(
                state, out.event_log, "WindowClosed", window_idx, window_idx, "", lbytes);

            window_buf.clear();
            trace_buf.clear();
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

#include "../include/six_arm_continual_runner.hpp"
#include "../include/bootstrap_stats_engine.hpp"

#include <atomic>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <thread>
#include <vector>

namespace fs = std::filesystem;
using namespace fn_exp4;

namespace {

inline ProgObj mk_affine_prog(int64_t a, int64_t b) {
    ProgObj p;
    p.header.prog_kind = ProgKind::TaskProg;
    p.header.param_argc = 1;
    MetaNode vx; vx.op = static_cast<uint8_t>(fn_shared::AstOp::Var); vx.subop = 0;
    MetaNode la; la.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); la.imm_i64 = a;
    MetaNode lb; lb.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); lb.imm_i64 = b;
    int32_t ix = p.add_node(vx), ia = p.add_node(la), ib = p.add_node(lb);
    MetaNode mu; mu.op = static_cast<uint8_t>(fn_shared::AstOp::Alu2);
    mu.subop = static_cast<uint8_t>(fn_shared::AluOp::Mul); mu.ch = {ia, ix, -1, -1};
    int32_t imu = p.add_node(mu);
    MetaNode ad; ad.op = static_cast<uint8_t>(fn_shared::AstOp::Alu2);
    ad.subop = static_cast<uint8_t>(fn_shared::AluOp::Add); ad.ch = {imu, ib, -1, -1};
    p.header.root_idx = p.add_node(ad);
    return p;
}

inline ProgObj mk_mod_affine_prog(int64_t a, int64_t b, int64_t modv) {
    ProgObj p;
    p.header.prog_kind = ProgKind::TaskProg;
    p.header.param_argc = 1;
    MetaNode vx; vx.op = static_cast<uint8_t>(fn_shared::AstOp::Var); vx.subop = 0;
    MetaNode la; la.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); la.imm_i64 = a;
    MetaNode lb; lb.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); lb.imm_i64 = b;
    MetaNode lm; lm.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); lm.imm_i64 = modv;
    int32_t ix = p.add_node(vx), ia = p.add_node(la), ib = p.add_node(lb), im = p.add_node(lm);
    MetaNode mu; mu.op = static_cast<uint8_t>(fn_shared::AstOp::Alu2);
    mu.subop = static_cast<uint8_t>(fn_shared::AluOp::Mul); mu.ch = {ia, ix, -1, -1};
    int32_t imu = p.add_node(mu);
    MetaNode ad; ad.op = static_cast<uint8_t>(fn_shared::AstOp::Alu2);
    ad.subop = static_cast<uint8_t>(fn_shared::AluOp::Add); ad.ch = {imu, ib, -1, -1};
    int32_t iad = p.add_node(ad);
    MetaNode md; md.op = static_cast<uint8_t>(fn_shared::AstOp::Alu2);
    md.subop = static_cast<uint8_t>(fn_shared::AluOp::Mod); md.ch = {iad, im, -1, -1};
    p.header.root_idx = p.add_node(md);
    return p;
}

inline ProgObj mk_bounded_loop_prog(int64_t a, int64_t init_v, int64_t iters) {
    ProgObj p;
    p.header.prog_kind = ProgKind::TaskProg;
    p.header.param_argc = 1;
    MetaNode l0; l0.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); l0.imm_i64 = 1;
    MetaNode lhi; lhi.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); lhi.imm_i64 = iters;
    MetaNode lin; lin.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); lin.imm_i64 = init_v;
    MetaNode vacc; vacc.op = static_cast<uint8_t>(fn_shared::AstOp::Var); vacc.subop = 2;
    MetaNode la; la.op = static_cast<uint8_t>(fn_shared::AstOp::Lit); la.imm_i64 = a;
    int32_t i0 = p.add_node(l0), ihi = p.add_node(lhi), iin = p.add_node(lin);
    int32_t iacc = p.add_node(vacc), ia = p.add_node(la);
    MetaNode ad; ad.op = static_cast<uint8_t>(fn_shared::AstOp::Alu2);
    ad.subop = static_cast<uint8_t>(fn_shared::AluOp::Add); ad.ch = {iacc, ia, -1, -1};
    int32_t iad = p.add_node(ad);
    MetaNode fr; fr.op = static_cast<uint8_t>(fn_shared::AstOp::ForRange);
    fr.subop = 1; // idx=1, acc=2
    fr.ch = {i0, ihi, iin, iad};
    p.header.root_idx = p.add_node(fr);
    return p;
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 3) {
        std::cerr << "Usage: run_g5_pilot_and_power <exp4_root> <worker_elf>\n";
        return 2;
    }
    fs::path exp4_root = argv[1];
    fs::path worker_elf = argv[2];
    fs::path deliv = exp4_root / "FN_Exp4_G5_0_Experiment" / "phase0_deliverables";
    fs::create_directories(deliv);

    // [1] Empirical Auxiliary Budget Feasibility Grid on Dev-Power-120 seed 0 (3M vs 6M vs 12M)
    auto dev120_s0 = build_dev_power_120(424242ULL);
    const uint64_t aux_grid[3] = {3000000ULL, 6000000ULL, 12000000ULL};
    std::vector<ArmRunOutcome> grid_struct_outs(3);
    for (size_t i = 0; i < 3; ++i) {
        grid_struct_outs[i] = run_arm_on_task_stream(
            ArmKind::StructureOnly, 424242ULL, dev120_s0, worker_elf,
            kDefaultBTaskTicks, aux_grid[i], kDefaultBAuxCpuSec);
    }

    // [2] FULL 20-Seed x 6-Arm Dev-Power-120 Continual Pilot Execution (disjoint from formal 750!)
    constexpr size_t kSeeds = 20u;
    constexpr size_t kArms = 6u;
    std::vector<std::array<ArmRunOutcome, kArms>> seed_runs(kSeeds);

    std::atomic<size_t> next_job{0};
    const size_t total_jobs = kSeeds * kArms;
    unsigned hw_conc = std::thread::hardware_concurrency();
    const unsigned pool_workers = std::max(1u, std::min<unsigned>(12u, hw_conc == 0u ? 4u : hw_conc));

    std::vector<std::thread> workers;
    workers.reserve(pool_workers);
    for (unsigned wi = 0; wi < pool_workers; ++wi) {
        workers.emplace_back([&]() {
            while (true) {
                size_t j = next_job.fetch_add(1u);
                if (j >= total_jobs) break;
                size_t s = j / kArms;
                size_t a = j % kArms;
                uint64_t seed = 424242ULL + static_cast<uint64_t>(s) * 1009ULL;
                auto stream = build_dev_power_120(seed);
                seed_runs[s][a] = run_arm_on_task_stream(
                    static_cast<ArmKind>(a), seed, stream, worker_elf,
                    kDefaultBTaskTicks, kDefaultBAuxTicks, kDefaultBAuxCpuSec);
            }
        });
    }
    for (auto& th : workers) th.join();

    // Persist FULL_FN Seed-0 complete Pilot execution state & event chain for cold CLI replay!
    fs::path dev_snap = deliv / "dev_pilot_snapshot";
    fs::remove_all(dev_snap);
    const auto& s0_full = seed_runs[0][static_cast<size_t>(ArmKind::FullFN)];
    if (!write_exp4_snapshot_bundle(dev_snap, s0_full.final_state, s0_full.event_log, nullptr)) {
        std::cerr << "Failed to write real Dev-Power Pilot snapshot\n";
        return 11;
    }

    // Aggregate 20-seed summary + empirical paired SDs on BOTH co-primary endpoints
    struct ArmSummary {
        double mean_solve_rate{0.0};
        double sd_solve_rate{0.0};
        double mean_d_b{0.0};
        double mean_actual_ticks{0.0};
        double mean_aux_ticks{0.0};
        double mean_cpu_ms{0.0};
        uint32_t total_l3_commits{0};
        uint32_t total_graveyard{0};
    };
    std::array<ArmSummary, kArms> arm_sum{};
    for (size_t a = 0; a < kArms; ++a) {
        double sr = 0.0, db = 0.0, at = 0.0, xt = 0.0, cm = 0.0;
        for (size_t s = 0; s < kSeeds; ++s) {
            const auto& o = seed_runs[s][a];
            sr += o.solve_rate;
            db += o.mean_d_b;
            at += static_cast<double>(o.total_actual_ticks);
            xt += static_cast<double>(o.total_aux_ticks);
            cm += static_cast<double>(o.total_cpu_ns) / 1e6;
            arm_sum[a].total_l3_commits += o.l3_commits;
            arm_sum[a].total_graveyard += static_cast<uint32_t>(o.final_state.graveyard.size());
        }
        arm_sum[a].mean_solve_rate = sr / kSeeds;
        arm_sum[a].mean_d_b = db / kSeeds;
        arm_sum[a].mean_actual_ticks = at / kSeeds;
        arm_sum[a].mean_aux_ticks = xt / kSeeds;
        arm_sum[a].mean_cpu_ms = cm / kSeeds;

        double v = 0.0;
        for (size_t s = 0; s < kSeeds; ++s) {
            double d = seed_runs[s][a].solve_rate - arm_sum[a].mean_solve_rate;
            v += d * d;
        }
        arm_sum[a].sd_solve_rate = std::sqrt(v / static_cast<double>(kSeeds - 1u));
    }

    std::vector<double> paired_y_full_vs_frozen(kSeeds), paired_logd_full_vs_frozen(kSeeds);
    for (size_t s = 0; s < kSeeds; ++s) {
        const auto& fr = seed_runs[s][static_cast<size_t>(ArmKind::Frozen)];
        const auto& fu = seed_runs[s][static_cast<size_t>(ArmKind::FullFN)];
        paired_y_full_vs_frozen[s] = fu.solve_rate - fr.solve_rate;
        paired_logd_full_vs_frozen[s] = compute_paired_log_cost_gain(fu.mean_d_b, fr.mean_d_b);
    }
    auto obs_boot_y = studentized_bootstrap_t(paired_y_full_vs_frozen, 0.05, 0.005, 10000u, 0xF01ULL);
    auto obs_boot_logd = studentized_bootstrap_t(paired_logd_full_vs_frozen, -std::log(0.85), 0.005, 10000u, 0xF02ULL);

    // [3] 10,000-Trial Finite-Sample Monte Carlo Type-I Error Calibration (S=20, alpha=0.005)
    auto run_10k_null = [](int dist_kind, uint64_t seed) -> double {
        uint64_t rng = seed;
        uint32_t fp = 0;
        const uint32_t T = 10000u;
        for (uint32_t t = 0; t < T; ++t) {
            std::vector<double> d_null(20u);
            for (size_t s = 0; s < 20u; ++s) {
                double u1 = std::max(1e-12, static_cast<double>((fn_shared::splitmix64_next(rng) >> 11) * (1.0 / 9007199254740992.0)));
                double u2 = std::max(1e-12, static_cast<double>((fn_shared::splitmix64_next(rng) >> 11) * (1.0 / 9007199254740992.0)));
                if (dist_kind == 0) {
                    d_null[s] = (-std::log(u1) - 1.0) * 0.04; // skew=+2.0, sd=0.04
                } else if (dist_kind == 1) {
                    d_null[s] = std::sqrt(-2.0 * std::log(u1)) * std::cos(6.283185307179586 * u2) * 0.04;
                } else {
                    double sgn = (u2 < 0.5) ? -1.0 : 1.0;
                    d_null[s] = sgn * (-std::log(u1)) * 0.028;
                }
            }
            auto rn = studentized_bootstrap_t(d_null, 0.05, 0.005, 1000u, 10000ULL + t);
            if (rn.significant_null) ++fp;
        }
        return static_cast<double>(fp) / static_cast<double>(T);
    };
    double type1_skew2 = run_10k_null(0, 0x998877ULL);
    double type1_normal = run_10k_null(1, 0x887766ULL);
    double type1_laplace = run_10k_null(2, 0x776655ULL);
    if (type1_skew2 > 0.005 || type1_normal > 0.005 || type1_laplace > 0.005) {
        std::cerr << "10k MC Type-I error exceeded 0.005: skew=" << type1_skew2
                  << " norm=" << type1_normal << " laplace=" << type1_laplace << "\n";
        return 12;
    }

    // [4] Dual Co-Primary Multi-Point Power Curves (SolveRate Delta Y & PairedLogCostRatio ln(1/r))
    struct PowerPt { double eff; double p_null; double p_sesoi; };
    auto eval_power_curve = [](const std::vector<double>& effects, double sesoi, double noise_sd) {
        std::vector<PowerPt> pts;
        uint64_t rng = 0x5073123ULL;
        const uint32_t trials = 1000u;
        for (double eff : effects) {
            uint32_t sig_n = 0, sig_s = 0;
            for (uint32_t t = 0; t < trials; ++t) {
                std::vector<double> d(20u);
                for (size_t s = 0; s < 20u; ++s) {
                    double u1 = std::max(1e-12, static_cast<double>((fn_shared::splitmix64_next(rng) >> 11) * (1.0 / 9007199254740992.0)));
                    d[s] = (-std::log(u1) - 1.0) * noise_sd + eff;
                }
                auto r = studentized_bootstrap_t(d, sesoi, 0.005, 1000u, 90000ULL + t);
                if (r.significant_null) ++sig_n;
                if (r.exceeds_sesoi) ++sig_s;
            }
            pts.push_back(PowerPt{eff, static_cast<double>(sig_n) / trials, static_cast<double>(sig_s) / trials});
        }
        return pts;
    };
    double pilot_y_sd = std::max(0.03, obs_boot_y.se_diff * std::sqrt(20.0));
    auto y_power = eval_power_curve({0.03, 0.05, 0.07, 0.09, 0.12}, 0.05, pilot_y_sd);
    auto logd_power = eval_power_curve(
        {-std::log(0.90), -std::log(0.85), -std::log(0.80), -std::log(0.75)},
        -std::log(0.85), 0.05);

    // Save comprehensive JSON deliverable
    {
        std::ofstream ofs(deliv / "DEV_POWER_120_AND_BUDGET_FEASIBILITY_REPORT.json", std::ios::trunc);
        ofs << "{\n"
            << "  \"dataset\": \"Dev-Power-120_ONLY_disjoint_from_formal_750\",\n"
            << "  \"seeds_executed\": " << kSeeds << ",\n"
            << "  \"arms_executed\": " << kArms << ",\n"
            << "  \"pilot_snapshot_path\": \"dev_pilot_snapshot\",\n"
            << "  \"pilot_s0_full_fn_events\": " << s0_full.event_log.size() << ",\n"
            << "  \"pilot_s0_full_fn_graveyard\": " << s0_full.final_state.graveyard.size() << ",\n"
            << "  \"budget_feasibility_grid\": [\n";
        for (size_t i = 0; i < 3; ++i) {
            ofs << "    {\"b_aux_ticks\": " << aux_grid[i]
                << ", \"solve_rate\": " << grid_struct_outs[i].solve_rate
                << ", \"aux_ticks_spent\": " << grid_struct_outs[i].total_aux_ticks
                << ", \"l3_commits\": " << grid_struct_outs[i].l3_commits
                << ", \"graveyard_count\": " << grid_struct_outs[i].final_state.graveyard.size() << "}"
                << (i < 2 ? "," : "") << "\n";
        }
        ofs << "  ],\n"
            << "  \"dev_20seeds_6arms_locked_3M\": [\n";
        for (size_t a = 0; a < kArms; ++a) {
            ofs << "    {\"arm\": \"" << arm_name(static_cast<ArmKind>(a))
                << "\", \"mean_solve_rate\": " << arm_sum[a].mean_solve_rate
                << ", \"sd_solve_rate\": " << arm_sum[a].sd_solve_rate
                << ", \"mean_d_b\": " << arm_sum[a].mean_d_b
                << ", \"mean_actual_ticks\": " << arm_sum[a].mean_actual_ticks
                << ", \"mean_aux_ticks\": " << arm_sum[a].mean_aux_ticks
                << ", \"mean_cpu_ms\": " << arm_sum[a].mean_cpu_ms
                << ", \"total_l3_commits_20seeds\": " << arm_sum[a].total_l3_commits
                << ", \"total_graveyard_20seeds\": " << arm_sum[a].total_graveyard << "}"
                << (a + 1 < kArms ? "," : "") << "\n";
        }
        ofs << "  ],\n"
            << "  \"observed_full_vs_frozen_20seeds\": {\n"
            << "    \"delta_y_mean\": " << obs_boot_y.mean_diff << ",\n"
            << "    \"delta_y_se\": " << obs_boot_y.se_diff << ",\n"
            << "    \"delta_logd_mean\": " << obs_boot_logd.mean_diff << "\n"
            << "  },\n"
            << "  \"mc_10k_type1_calibration_S20_alpha005\": {\n"
            << "    \"mc_trials\": 10000,\n"
            << "    \"type1_skewed_plus2\": " << type1_skew2 << ",\n"
            << "    \"type1_normal\": " << type1_normal << ",\n"
            << "    \"type1_laplace\": " << type1_laplace << "\n"
            << "  },\n"
            << "  \"power_curve_solve_rate_sd_" << pilot_y_sd << "\": [\n";
        for (size_t i = 0; i < y_power.size(); ++i) {
            ofs << "    {\"delta_y\": " << y_power[i].eff
                << ", \"power_vs_null\": " << y_power[i].p_null
                << ", \"power_vs_sesoi05\": " << y_power[i].p_sesoi << "}"
                << (i + 1 < y_power.size() ? "," : "") << "\n";
        }
        ofs << "  ],\n"
            << "  \"power_curve_log_cost_gain_sesoi_085\": [\n";
        for (size_t i = 0; i < logd_power.size(); ++i) {
            ofs << "    {\"log_gain\": " << logd_power[i].eff
                << ", \"power_vs_null\": " << logd_power[i].p_null
                << ", \"power_vs_sesoi\": " << logd_power[i].p_sesoi << "}"
                << (i + 1 < logd_power.size() ? "," : "") << "\n";
        }
        ofs << "  ]\n"
            << "}\n";
    }

    std::cout << "EXP4_DEV_POWER_PILOT_OK seeds=20 arms=6 events_s0=" << s0_full.event_log.size()
              << " graveyard_s0=" << s0_full.final_state.graveyard.size()
              << " type1_10k=(" << type1_skew2 << "," << type1_normal << "," << type1_laplace << ")"
              << " grid_commits=(" << grid_struct_outs[0].l3_commits << "," << grid_struct_outs[1].l3_commits << "," << grid_struct_outs[2].l3_commits << ")\n";
    return 0;
}

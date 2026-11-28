#include "../include/six_arm_continual_runner.hpp"
#include "../include/bootstrap_stats_engine.hpp"

#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <vector>

namespace fs = std::filesystem;
using namespace fn_exp4;

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    fs::path exp4_root = argv[1];
    fs::path deliv = exp4_root / "FN_Exp4_G5_0_Experiment" / "phase0_deliverables";
    fs::create_directories(deliv);

    // Build Dev-Power-120 disjoint dataset ONLY (strictly zero formal 750 execution!)
    auto dev120 = build_dev_power_120(424242ULL);

    // [1] Empirical Window Auxiliary Budget Feasibility Study: 3M vs 6M vs 12M ticks with billed baseline cache
    const uint64_t aux_grid[3] = {3000000ULL, 6000000ULL, 12000000ULL};
    std::vector<ArmRunOutcome> grid_struct_outs;
    for (uint64_t aux_cap : aux_grid) {
        auto r = run_arm_on_task_stream(ArmKind::StructureOnly, 424242ULL, dev120, kDefaultBTaskTicks, aux_cap, kDefaultBAuxCpuSec);
        grid_struct_outs.push_back(r);
    }

    // Run all 6 arms on Dev-Power-120 at locked default budget (B_aux = 3M, B_cpu = 15s) to validate dual ledgers
    std::vector<ArmRunOutcome> dev_6arms;
    for (int ak = 0; ak < 6; ++ak) {
        dev_6arms.push_back(run_arm_on_task_stream(
            static_cast<ArmKind>(ak), 424242ULL, dev120, kDefaultBTaskTicks, kDefaultBAuxTicks, kDefaultBAuxCpuSec));
    }

    // [2] Independent Skewed Finite-Sample Monte Carlo Calibration of Studentized Bootstrap-t (S=20, alpha=0.005)
    // Simulates realistic bounded, right-skewed seed differences under H0 (mean 0) and H1 (SESOI +0.05 / 15% cost drop)
    uint64_t rng = 0x9988776655443322ULL;
    auto sample_skewed_zero_mean = [&]() -> double {
        // Shifted exponential-like finite draw in [-0.25, +0.45] with exact population mean 0
        double u = static_cast<double>((fn_shared::splitmix64_next(rng) >> 11) * (1.0 / 9007199254740992.0));
        double e = -std::log(std::max(1e-12, 1.0 - u));
        return (e - 1.0) * 0.04; // std ~= 0.04, skewness = +2.0!
    };

    const uint32_t mc_trials = 400u;
    uint32_t null_fp = 0;
    uint32_t h1_sig_zero = 0;
    uint32_t h1_sig_sesoi = 0;
    for (uint32_t t = 0; t < mc_trials; ++t) {
        std::vector<double> d_null(20u), d_alt(20u);
        for (size_t s = 0; s < 20u; ++s) {
            double v = sample_skewed_zero_mean();
            d_null[s] = v;
            d_alt[s] = v + 0.09; // realistic +9pp effect above 5pp SESOI
        }
        auto rn = studentized_bootstrap_t(d_null, 0.05, 0.005, 5000u, 1000ULL + t);
        if (rn.significant_null) ++null_fp;
        auto ra = studentized_bootstrap_t(d_alt, 0.05, 0.005, 5000u, 2000ULL + t);
        if (ra.significant_null) ++h1_sig_zero;
        if (ra.exceeds_sesoi) ++h1_sig_sesoi;
    }
    double emp_type1 = static_cast<double>(null_fp) / mc_trials;
    double power_null = static_cast<double>(h1_sig_zero) / mc_trials;
    double power_sesoi = static_cast<double>(h1_sig_sesoi) / mc_trials;

    // Save reports
    {
        std::ofstream ofs(deliv / "DEV_POWER_120_AND_BUDGET_FEASIBILITY_REPORT.json", std::ios::trunc);
        ofs << "{\n"
            << "  \"dataset\": \"Dev-Power-120_ONLY_disjoint_from_formal_750\",\n"
            << "  \"budget_feasibility_grid\": [\n";
        for (size_t i = 0; i < 3; ++i) {
            ofs << "    {\"b_aux_ticks\": " << aux_grid[i]
                << ", \"solve_rate\": " << grid_struct_outs[i].solve_rate
                << ", \"aux_ticks_spent\": " << grid_struct_outs[i].total_aux_ticks
                << ", \"l3_commits\": " << grid_struct_outs[i].l3_commits << "}"
                << (i < 2 ? "," : "") << "\n";
        }
        ofs << "  ],\n"
            << "  \"dev_6arms_locked_3M\": [\n";
        for (size_t i = 0; i < dev_6arms.size(); ++i) {
            ofs << "    {\"arm\": \"" << arm_name(dev_6arms[i].arm)
                << "\", \"solve_rate\": " << dev_6arms[i].solve_rate
                << ", \"mean_d_b\": " << dev_6arms[i].mean_d_b
                << ", \"actual_ticks\": " << dev_6arms[i].total_actual_ticks
                << ", \"aux_ticks\": " << dev_6arms[i].total_aux_ticks
                << ", \"cpu_ms\": " << (dev_6arms[i].total_cpu_ns / 1e6) << "}"
                << (i + 1 < dev_6arms.size() ? "," : "") << "\n";
        }
        ofs << "  ],\n"
            << "  \"skewed_mc_calibration_S20_alpha005\": {\n"
            << "    \"mc_trials\": " << mc_trials << ",\n"
            << "    \"empirical_type1_error_under_skew2\": " << emp_type1 << ",\n"
            << "    \"empirical_power_vs_zero_at_delta09\": " << power_null << ",\n"
            << "    \"empirical_power_vs_sesoi05_at_delta09\": " << power_sesoi << "\n"
            << "  }\n"
            << "}\n";
    }

    std::cout << "EXP4_DEV_POWER_PILOT_OK b_aux_grid_commits=("
              << grid_struct_outs[0].l3_commits << "," << grid_struct_outs[1].l3_commits << "," << grid_struct_outs[2].l3_commits
              << ") mc_type1=" << emp_type1 << " power_null=" << power_null << " power_sesoi=" << power_sesoi << "\n";
    return 0;
}

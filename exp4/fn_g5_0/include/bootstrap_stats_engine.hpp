#pragma once

#include "../../../shared_kernel/include/fn_shared/unified_ast_vm.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace fn_exp4 {

struct BootstrapTReport {
    double mean_diff{0.0};
    double se_diff{0.0};
    double obs_t{0.0};
    double p_two_sided_null{1.0};
    double p_one_sided_sesoi{1.0};
    double ci_lo{0.0};
    double ci_hi{0.0};
    double ci_level{0.995};
    bool significant_null{false};
    bool exceeds_sesoi{false};
    bool all_zero_degenerate{false};
    uint32_t zero_var_resamples{0};
};

// Asymptotic pivotal Studentized Bootstrap-t over N paired seed differences.
// Deterministic handling for:
//   (a) All-zero / zero sample variance diffs (s_d == 0): p = 1.0, CI = [mean, mean], NO false significance!
//   (b) Zero-variance bootstrap resample (s* == 0): deterministic finite sentinel +/-1e6 (never NaN/Inf).
inline BootstrapTReport studentized_bootstrap_t(
    const std::vector<double>& diffs,
    double sesoi_min_gain,
    double alpha_two_sided = 0.005, // 99.5% CI by default; pass 0.0025 for Holm rank-0 in Gate C2 (99.75% CI)
    uint32_t resamples = 100000u,
    uint64_t rng_seed = 0x57A75EEDULL) {
    BootstrapTReport rep;
    rep.ci_level = 1.0 - alpha_two_sided;
    const size_t n = diffs.size();
    if (n < 2u) return rep;

    double sum = 0.0;
    for (double v : diffs) sum += v;
    double mu = sum / static_cast<double>(n);
    rep.mean_diff = mu;

    double ss = 0.0;
    for (double v : diffs) {
        double dv = v - mu;
        ss += dv * dv;
    }
    double var = ss / static_cast<double>(n - 1u);
    double se = std::sqrt(var / static_cast<double>(n));
    rep.se_diff = se;

    // Boundary Case #1 & #2 from Final Review #4: exact handling of zero observed variance
    if (se <= 1e-15) {
        rep.all_zero_degenerate = (std::abs(mu) <= 1e-15);
        rep.ci_lo = mu;
        rep.ci_hi = mu;
        if (rep.all_zero_degenerate) {
            rep.obs_t = 0.0;
            rep.p_two_sided_null = 1.0;
            rep.p_one_sided_sesoi = 1.0;
            rep.significant_null = false;
            rep.exceeds_sesoi = false;
        } else {
            // Unanimous constant non-zero shift: report deterministic point mass at mu
            rep.obs_t = (mu > 0.0 ? 1e6 : -1e6);
            rep.p_two_sided_null = 1.0 / static_cast<double>(resamples + 1u);
            rep.p_one_sided_sesoi = (mu > sesoi_min_gain) ? (1.0 / static_cast<double>(resamples + 1u)) : 1.0;
            rep.significant_null = (rep.p_two_sided_null < alpha_two_sided);
            rep.exceeds_sesoi = (mu > sesoi_min_gain) && rep.significant_null;
        }
        return rep;
    }

    double obs_t = mu / se;
    rep.obs_t = obs_t;
    double obs_t_sesoi = (mu - sesoi_min_gain) / se;

    std::vector<double> centered(n);
    for (size_t i = 0; i < n; ++i) centered[i] = diffs[i] - mu;

    std::vector<double> t_stars;
    t_stars.reserve(resamples);
    uint32_t null_ge = 0;
    uint32_t sesoi_ge = 0;
    uint64_t rng = rng_seed;

    for (uint32_t r = 0; r < resamples; ++r) {
        double b_sum = 0.0;
        double b_vals[64]; // supports up to 64 seeds cleanly on stack
        for (size_t i = 0; i < n; ++i) {
            size_t idx = static_cast<size_t>(fn_shared::splitmix64_next(rng) % n);
            double x = centered[idx];
            b_vals[i] = x;
            b_sum += x;
        }
        double b_mu = b_sum / static_cast<double>(n);
        double b_ss = 0.0;
        for (size_t i = 0; i < n; ++i) {
            double d = b_vals[i] - b_mu;
            b_ss += d * d;
        }
        double b_se = std::sqrt((b_ss / static_cast<double>(n - 1u)) / static_cast<double>(n));
        double ts = 0.0;
        if (b_se <= 1e-15) {
            ++rep.zero_var_resamples;
            // Bounded deterministic variance floor using observed SE scale (avoids +/-1e6 CI explosion)
            double eff_se = std::max(1e-12, se * 0.25);
            ts = (std::abs(b_mu) <= 1e-15) ? 0.0 : (b_mu / eff_se);
        } else {
            ts = b_mu / b_se;
        }
        t_stars.push_back(ts);
        if (std::abs(ts) >= std::abs(obs_t)) ++null_ge;
        if (ts >= obs_t_sesoi) ++sesoi_ge;
    }

    rep.p_two_sided_null = static_cast<double>(null_ge + 1u) / static_cast<double>(resamples + 1u);
    rep.p_one_sided_sesoi = static_cast<double>(sesoi_ge + 1u) / static_cast<double>(resamples + 1u);

    std::sort(t_stars.begin(), t_stars.end());
    size_t idx_lo = static_cast<size_t>(std::floor((alpha_two_sided / 2.0) * resamples));
    size_t idx_hi = static_cast<size_t>(std::ceil((1.0 - alpha_two_sided / 2.0) * resamples)) - 1u;
    idx_lo = std::min<size_t>(idx_lo, static_cast<size_t>(resamples - 1u));
    idx_hi = std::min<size_t>(idx_hi, static_cast<size_t>(resamples - 1u));
    double q_lo = t_stars[idx_lo];
    double q_hi = t_stars[idx_hi];
    // Pivotal Studentized Bootstrap CI: mu - q_hi*se .. mu - q_lo*se
    rep.ci_lo = mu - q_hi * se;
    rep.ci_hi = mu - q_lo * se;
    rep.significant_null = (rep.p_two_sided_null < alpha_two_sided);
    rep.exceeds_sesoi = rep.significant_null && (rep.p_one_sided_sesoi < (alpha_two_sided / 2.0)) && (rep.ci_lo > sesoi_min_gain);
    return rep;
}

// Secondary auxiliary TOST at explicit 99.0% CI (distinct from primary 99.5%/99.75% confirmation CIs!)
struct TostAuxReport {
    double ci_99_lo{0.0};
    double ci_99_hi{0.0};
    bool practically_equivalent{false};
};

inline TostAuxReport secondary_tost_99(
    const std::vector<double>& diffs,
    double sesoi_abs_bound,
    uint32_t resamples = 100000u,
    uint64_t rng_seed = 0x705799ULL) {
    // One-sided 0.005 each side corresponds cleanly to two-sided alpha=0.01 -> 99.0% CI
    auto r = studentized_bootstrap_t(diffs, sesoi_abs_bound, 0.01, resamples, rng_seed);
    TostAuxReport out;
    out.ci_99_lo = r.ci_lo;
    out.ci_99_hi = r.ci_hi;
    out.practically_equivalent = (!r.all_zero_degenerate || sesoi_abs_bound > 0.0) &&
                                 (r.ci_lo > -sesoi_abs_bound && r.ci_hi < sesoi_abs_bound);
    return out;
}

// Log-cost reduction helper: defines negative paired log ratio so positive value = speedup
//   gain_log_s = -ln(D_bar_arm / D_bar_ref) = ln(D_bar_ref / D_bar_arm)
//   SESOI target for >= 15% reduction (ratio <= 0.85): gain_log_s > -ln(0.85) ~= 0.1625189
inline double compute_paired_log_cost_gain(double d_bar_arm, double d_bar_ref) noexcept {
    double a = std::max(1.0, d_bar_arm);
    double r = std::max(1.0, d_bar_ref);
    return std::log(r / a);
}

// Complete 4-hypothesis Holm step-down family for Gate C2:
//   H0: S_01 vs S_00 (Y), H1: S_01 vs S_00 (log D_B),
//   H2: Structure-only vs Bandit-L1 (Y), H3: Structure-only vs Bandit-L1 (log D_B)
struct GateC2HolmFamilyResult {
    std::array<BootstrapTReport, 4> tests{};
    std::array<uint32_t, 4> sorted_order{};
    std::array<bool, 4> holm_rejected{};
};

inline GateC2HolmFamilyResult evaluate_gate_c2_holm_family(
    const std::vector<double>& s01_y_diffs,
    const std::vector<double>& s01_logd_diffs,
    const std::vector<double>& bandit_y_diffs,
    const std::vector<double>& bandit_logd_diffs,
    double fwer = 0.01,
    uint32_t resamples = 100000u) {
    GateC2HolmFamilyResult res;
    const double sesoi_y = 0.05;
    const double sesoi_logd = -std::log(0.85);
    // Compute initial CIs at strictest step-down level alpha/4 = 0.0025 (99.75% CI)
    double strictest_alpha = fwer / 4.0;
    res.tests[0] = studentized_bootstrap_t(s01_y_diffs, sesoi_y, strictest_alpha, resamples, 0xC201ULL);
    res.tests[1] = studentized_bootstrap_t(s01_logd_diffs, sesoi_logd, strictest_alpha, resamples, 0xC202ULL);
    res.tests[2] = studentized_bootstrap_t(bandit_y_diffs, sesoi_y, strictest_alpha, resamples, 0xC203ULL);
    res.tests[3] = studentized_bootstrap_t(bandit_logd_diffs, sesoi_logd, strictest_alpha, resamples, 0xC204ULL);

    res.sorted_order = {0u, 1u, 2u, 3u};
    std::sort(res.sorted_order.begin(), res.sorted_order.end(), [&](uint32_t a, uint32_t b) {
        return res.tests[a].p_two_sided_null < res.tests[b].p_two_sided_null;
    });
    for (size_t k = 0; k < 4u; ++k) {
        uint32_t idx = res.sorted_order[k];
        double thresh = fwer / static_cast<double>(4u - k);
        if (res.tests[idx].p_two_sided_null <= thresh) {
            res.holm_rejected[idx] = true;
        } else {
            break;
        }
    }
    return res;
}

} // namespace fn_exp4

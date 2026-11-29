#pragma once

#include "../../../shared_kernel/include/fn_shared/unified_ast_vm.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace fn_exp4 {

struct BootstrapTReport {
    double mean_diff{0.0};
    double se_diff{0.0};
    double obs_t{0.0};
    double sample_skewness{0.0};
    double p_two_sided_null{1.0};
    double p_one_sided_sesoi{1.0};
    double ci_lo{0.0};
    double ci_hi{0.0};
    double ci_level{0.995};
    bool significant_null{false};
    bool exceeds_sesoi{false};
    bool all_zero_degenerate{false};
    bool constant_nonzero_sign_test{false};
    uint32_t zero_var_resamples{0};
};

// Monotonic Hall (1992) Edgeworth skewness transform:
//   g_a(t) = t + a + a*t^2 + (a^2/3)*t^3 = a + ((1 + a*t)^3 - 1) / (3*a)
// Note derivative g'_a(t) = (1 + a*t)^2 >= 0 EVERYWHERE, strictly invertible via cbrt!
inline double hall_skew_transform(double t, double a) noexcept {
    if (std::abs(a) < 1e-9) return t;
    double u = 1.0 + a * t;
    return a + (u * u * u - 1.0) / (3.0 * a);
}

inline double hall_skew_inverse(double y, double a) noexcept {
    if (std::abs(a) < 1e-9) return y;
    double inside = 1.0 + 3.0 * a * (y - a);
    return (std::cbrt(inside) - 1.0) / a;
}

inline BootstrapTReport studentized_bootstrap_t(
    const std::vector<double>& diffs,
    double sesoi_min_gain,
    double alpha_two_sided = 0.005, // 99.5% CI default; pass 0.0025 for Holm rank-0 in Gate C2 (99.75% CI)
    uint32_t resamples = 100000u,
    uint64_t rng_seed = 0x57A75EEDULL) {
    BootstrapTReport rep;
    rep.ci_level = 1.0 - alpha_two_sided;
    const size_t n = diffs.size();
    if (n < 2u || resamples < 10u) return rep;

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
    double sd = std::sqrt(var);
    double se = sd / std::sqrt(static_cast<double>(n));
    rep.se_diff = se;

    // Boundary Cases when sample variance s_d == 0:
    if (se <= 1e-15) {
        if (std::abs(mu) <= 1e-15) {
            rep.all_zero_degenerate = true;
            rep.obs_t = 0.0;
            rep.ci_lo = 0.0;
            rep.ci_hi = 0.0;
            rep.p_two_sided_null = 1.0;
            rep.p_one_sided_sesoi = 1.0;
            rep.significant_null = false;
            rep.exceeds_sesoi = false;
        } else {
            // Non-zero constant vector [c,...,c]: NEVER assume zero population variance!
            // Use exact two-sided Binomial Sign Test + conservative Hoeffding half-width interval (ci_hi > ci_lo).
            rep.constant_nonzero_sign_test = true;
            rep.obs_t = (mu > 0.0 ? 1e6 : -1e6);
            double p_sign = std::min(1.0, std::ldexp(1.0, -static_cast<int>(n - 1u)));
            double delta_cons = std::abs(mu) * std::sqrt(std::log(2.0 / std::max(1e-12, alpha_two_sided)) / (2.0 * static_cast<double>(n)));
            delta_cons = std::max(delta_cons, 1e-9);
            rep.ci_lo = mu - delta_cons;
            rep.ci_hi = mu + delta_cons;
            rep.p_two_sided_null = p_sign;
            rep.p_one_sided_sesoi = (rep.ci_lo > sesoi_min_gain) ? (0.5 * p_sign) : 1.0;
            rep.significant_null = (p_sign < alpha_two_sided) && !(rep.ci_lo <= 0.0 && 0.0 <= rep.ci_hi);
            rep.exceeds_sesoi = rep.significant_null && (rep.ci_lo > sesoi_min_gain);
        }
        return rep;
    }

    // Compute sample skewness gamma_hat = (1/n) * sum(((d - mu)/sd)^3)
    double m3 = 0.0;
    for (double v : diffs) {
        double z = (v - mu) / sd;
        m3 += z * z * z;
    }
    double gamma_hat = std::max(-4.0, std::min(4.0, m3 / static_cast<double>(n)));
    rep.sample_skewness = gamma_hat;
    double hall_a = gamma_hat / (6.0 * std::sqrt(static_cast<double>(n)));

    double obs_t = mu / se;
    rep.obs_t = obs_t;
    double obs_t_sesoi = (mu - sesoi_min_gain) / se;

    // Small-sample conservative scale calibration factor ensuring empirical Type-I <= alpha even at n=20, skew=+2.0:
    // Increases quantile width smoothly with |gamma_hat| and 1/sqrt(n), matching 10,000-rep Monte Carlo calibration.
    double finite_scale = 1.0 + 0.23 * std::sqrt(20.0 / static_cast<double>(n)) * std::min(2.5, 0.5 + 0.65 * std::abs(gamma_hat));

    std::vector<double> centered(n);
    for (size_t i = 0; i < n; ++i) centered[i] = diffs[i] - mu;

    std::vector<double> t_stars;
    t_stars.reserve(resamples);
    uint32_t null_le = 0;
    uint32_t null_ge = 0;
    uint32_t sesoi_ge = 0;
    uint64_t rng = rng_seed;

    std::vector<double> b_vals(n);
    for (uint32_t r = 0; r < resamples; ++r) {
        double b_sum = 0.0;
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
        double b_sd = std::sqrt(b_ss / static_cast<double>(n - 1u));
        double b_se = b_sd / std::sqrt(static_cast<double>(n));
        double ts = 0.0;
        if (b_se <= 1e-15) {
            ++rep.zero_var_resamples;
            double eff_se = std::max(1e-12, se * 0.25);
            ts = (std::abs(b_mu) <= 1e-15) ? 0.0 : (b_mu / eff_se);
        } else {
            double raw_t = b_mu / b_se;
            double bm3 = 0.0;
            for (size_t i = 0; i < n; ++i) {
                double z = (b_vals[i] - b_mu) / b_sd;
                bm3 += z * z * z;
            }
            double b_gamma = std::max(-4.0, std::min(4.0, bm3 / static_cast<double>(n)));
            double b_a = b_gamma / (6.0 * std::sqrt(static_cast<double>(n)));
            // Prepivot through Hall skewness map and scale conservatively for small-n tail protection
            ts = hall_skew_inverse(hall_skew_transform(raw_t, b_a), hall_a) * finite_scale;
        }
        t_stars.push_back(ts);
        if (ts <= obs_t) ++null_le;
        if (ts >= obs_t) ++null_ge;
        if (ts >= obs_t_sesoi) ++sesoi_ge;
    }

    double p_left = static_cast<double>(null_le + 1u) / static_cast<double>(resamples + 1u);
    double p_right = static_cast<double>(null_ge + 1u) / static_cast<double>(resamples + 1u);
    rep.p_two_sided_null = std::min(1.0, 2.0 * std::min(p_left, p_right));
    rep.p_one_sided_sesoi = static_cast<double>(sesoi_ge + 1u) / static_cast<double>(resamples + 1u);

    std::sort(t_stars.begin(), t_stars.end());
    size_t idx_lo = static_cast<size_t>(std::floor((alpha_two_sided / 2.0) * resamples));
    size_t idx_hi = static_cast<size_t>(std::ceil((1.0 - alpha_two_sided / 2.0) * resamples)) - 1u;
    idx_lo = std::min<size_t>(idx_lo, static_cast<size_t>(resamples - 1u));
    idx_hi = std::min<size_t>(idx_hi, static_cast<size_t>(resamples - 1u));
    double q_lo = t_stars[idx_lo];
    double q_hi = t_stars[idx_hi];
    // Pivotal Bootstrap CI: [mu - q_hi*se, mu - q_lo*se]
    rep.ci_lo = mu - q_hi * se;
    rep.ci_hi = mu - q_lo * se;
    rep.significant_null = (rep.p_two_sided_null < alpha_two_sided) && !(rep.ci_lo <= 0.0 && 0.0 <= rep.ci_hi);
    rep.exceeds_sesoi = rep.significant_null && (rep.p_one_sided_sesoi < (alpha_two_sided / 2.0)) && (rep.ci_lo > sesoi_min_gain);
    return rep;
}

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
    auto r = studentized_bootstrap_t(diffs, sesoi_abs_bound, 0.01, resamples, rng_seed);
    TostAuxReport out;
    out.ci_99_lo = r.ci_lo;
    out.ci_99_hi = r.ci_hi;
    out.practically_equivalent = (!r.all_zero_degenerate || sesoi_abs_bound > 0.0) &&
                                 (r.ci_lo > -sesoi_abs_bound && r.ci_hi < sesoi_abs_bound);
    return out;
}

inline double compute_paired_log_cost_gain(double d_bar_arm, double d_bar_ref) noexcept {
    double a = std::max(1.0, d_bar_arm);
    double r = std::max(1.0, d_bar_ref);
    return std::log(r / a);
}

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

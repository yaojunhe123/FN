#pragma once
// ============================================================================
// PRIVILEGED ORACLE & THEORETICAL REFERENCE ONLY (fair_ranking_eligible = false)
// FORBIDDEN IN C0 WORKER (`c0_phase1_learner_worker.cpp`) & CLEANROOM SEARCH
// (`phase1_cleanroom_search.hpp`).
// Strictly isolated for D_Oracle control arm & formal theoretical verification.
// ============================================================================

#include "../../fn_phase0/include/kraft_codec.hpp"

#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace fn_exp {
namespace oracle_ref {

struct PrivilegedClosureRef {
    std::string algebra_id;
    std::string kind;
    uint32_t    dimension{0};
    uint32_t    mul_ops_per_step{0};
    bool        associative_ok{false};
    bool        exact_trace_ok{false};
    std::string status{"rejected"};
    std::string witness_failure;
    double      variational_cost{0.0};
};

// Theoretical reference closures strictly for the privileged D_Oracle reference arm.
// Autonomous learning arms MUST use discover_algebraic_closures_from_trace() instead.
inline std::vector<PrivilegedClosureRef> run_privileged_oracle_closure_reference(
    int64_t p1,
    int64_t p2,
    int64_t modulus,
    uint64_t ticks_weight_lambda) {
    auto em = [&](__int128 x) -> int64_t {
        __int128 q = 0, r = 0;
        checked_ediv_emod(x, modulus, q, r);
        return static_cast<int64_t>(r);
    };
    std::vector<int64_t> u{0, 1};
    for (int i = 2; i <= 12; ++i) {
        u.push_back(em(static_cast<__int128>(p1) * u[i - 1] + static_cast<__int128>(p2) * u[i - 2]));
    }

    std::vector<PrivilegedClosureRef> out;

    // 1. 1D scalar ratio closure
    {
        PrivilegedClosureRef c;
        c.algebra_id = "oracle_ref_1d_scalar";
        c.kind = "scalar_homomorphism_1d";
        c.dimension = 1;
        c.mul_ops_per_step = 1;
        bool ok = true;
        for (size_t i = 2; i < u.size(); ++i) {
            if (em(static_cast<__int128>(u[2]) * u[i - 1]) != em(static_cast<__int128>(u[1]) * u[i])) {
                ok = false;
                c.witness_failure = "non_multiplicative_at_k=" + std::to_string(i) +
                                    "(exp=" + std::to_string(u[i]) + ")";
                break;
            }
        }
        c.exact_trace_ok = ok;
        c.associative_ok = ok;
        c.status = ok ? "accepted" : "rejected";
        c.variational_cost = 1e12;
        out.push_back(c);
    }

    // 2. 4D 2x2 matrix closure (8 multiplications per compose)
    {
        struct M4 { int64_t a, b, c, d; };
        auto mul4 = [&](M4 x, M4 y) -> M4 {
            return {
                em(static_cast<__int128>(x.a) * y.a + static_cast<__int128>(x.b) * y.c),
                em(static_cast<__int128>(x.a) * y.b + static_cast<__int128>(x.b) * y.d),
                em(static_cast<__int128>(x.c) * y.a + static_cast<__int128>(x.d) * y.c),
                em(static_cast<__int128>(x.c) * y.b + static_cast<__int128>(x.d) * y.d)
            };
        };
        M4 gen{em(p1), em(1), em(p2), 0};
        M4 cur{1, 0, 0, 1};
        bool ok = true;
        for (size_t k = 0; k < u.size(); ++k) {
            if (cur.b != u[k]) { ok = false; break; }
            cur = mul4(cur, gen);
        }
        PrivilegedClosureRef c;
        c.algebra_id = "oracle_ref_4d_mat2x2_8mul";
        c.kind = "matrix_closure_4d_8mul";
        c.dimension = 4;
        c.mul_ops_per_step = 8;
        c.associative_ok = ok;
        c.exact_trace_ok = ok;
        c.status = ok ? "superseded_by_compact" : "rejected";
        c.variational_cost = 420.0 + static_cast<double>(ticks_weight_lambda) * std::log2(8.0 * 30.0);
        out.push_back(c);
    }

    // 3. 2D direct quotient algebra (6 multiplications per compose)
    {
        struct Q2 { int64_t q0, q1; };
        auto mul6 = [&](Q2 x, Q2 y) -> Q2 {
            __int128 bd = static_cast<__int128>(x.q1) * y.q1;
            __int128 ac = static_cast<__int128>(x.q0) * y.q0;
            __int128 ad = static_cast<__int128>(x.q0) * y.q1;
            __int128 bc = static_cast<__int128>(x.q1) * y.q0;
            return {
                em(ac + static_cast<__int128>(p2) * bd),
                em(ad + bc + static_cast<__int128>(p1) * bd)
            };
        };
        Q2 gen{0, 1};
        Q2 cur{1, 0};
        bool ok = true;
        for (size_t k = 0; k < u.size(); ++k) {
            if (cur.q1 != u[k]) { ok = false; break; }
            cur = mul6(cur, gen);
        }
        PrivilegedClosureRef c;
        c.algebra_id = "oracle_ref_2d_quotient_6mul";
        c.kind = "quotient_ring_2d_6mul";
        c.dimension = 2;
        c.mul_ops_per_step = 6;
        c.associative_ok = ok;
        c.exact_trace_ok = ok;
        c.status = ok ? "superseded_by_5mul_reorg" : "rejected";
        c.variational_cost = 310.0 + static_cast<double>(ticks_weight_lambda) * std::log2(6.0 * 30.0);
        out.push_back(c);
    }

    // 4. 2D second-order reorganized quotient algebra (5 multiplications per compose)
    {
        struct Q2 { int64_t q0, q1; };
        auto mul5 = [&](Q2 x, Q2 y) -> Q2 {
            __int128 m0 = static_cast<__int128>(x.q0) * y.q0;
            __int128 m1 = static_cast<__int128>(x.q1) * y.q1;
            __int128 m2 = static_cast<__int128>(x.q0 + x.q1) * (y.q0 + y.q1);
            return {
                em(m0 + static_cast<__int128>(p2) * m1),
                em(m2 - m0 + static_cast<__int128>(p1 - 1) * m1)
            };
        };
        Q2 gen{0, 1};
        Q2 cur{1, 0};
        bool ok = true;
        for (size_t k = 0; k < u.size(); ++k) {
            if (cur.q1 != u[k]) { ok = false; break; }
            cur = mul5(cur, gen);
        }
        PrivilegedClosureRef c;
        c.algebra_id = "oracle_ref_2d_quotient_5mul";
        c.kind = "quotient_ring_2d_5mul_reorg";
        c.dimension = 2;
        c.mul_ops_per_step = 5;
        c.associative_ok = ok;
        c.exact_trace_ok = ok;
        c.status = ok ? "accepted" : "rejected";
        c.variational_cost = 250.0 + static_cast<double>(ticks_weight_lambda) * std::log2(5.0 * 30.0);
        out.push_back(c);
    }
    return out;
}

} // namespace oracle_ref
} // namespace fn_exp

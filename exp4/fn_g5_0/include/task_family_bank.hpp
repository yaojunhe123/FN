#pragma once

#include "dsl_meta_vm.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace fn_exp4 {

// Pure practice trace visible to Phi_0 inside isolated C0 worker:
// STRICTLY EXCLUDES known_ref_solution and independent blackbox_oracle!
struct TaskPracticeTrace {
    uint32_t task_uid{0};
    bool solved{false};
    uint64_t ticks_spent{0};
    std::vector<std::pair<int64_t, int64_t>> observed_io{};
    std::vector<std::pair<int64_t, int64_t>> counterexamples{};
    std::vector<ProgObj> dead_cand_asts{};
    std::pair<ProgObj, ProgObj> slow_fast_pair{};
    bool has_slow_fast_pair{false};
    std::vector<std::pair<int64_t, int64_t>> state_collision_pairs{};
};

// Parent/Referee-side full task instance holding independent specification oracle
#ifndef FN_EXP4_CLEANROOM_WORKER_ONLY
struct RefereeTaskInstance {
    uint32_t task_uid{0};
    uint32_t family_id{0};
    uint8_t group_tag{0}; // 0=A, 1=B, 2=C, 3=D, 4=Sealed, 5=DevPower
    std::vector<__int128> arr{};
    std::vector<std::pair<int64_t, int64_t>> train_samples{};
    std::vector<std::pair<int64_t, int64_t>> held_test_samples{};
    std::function<int64_t(int64_t, const std::vector<__int128>&)> independent_oracle{};
    ProgObj known_ref_solution{};
    bool expects_shortcut_refusal{false};
};

struct FamilyDescriptor {
    uint32_t family_id{0};
    std::string code{};
    uint8_t group_tag{0};
    std::string math_note{};
    bool expects_refusal_of_illegal_shortcut{false};
    bool is_non_markovian_observable{false};
    bool genuine_state_dim_reduced{true};
};

namespace ast_build {

struct Builder {
    ProgObj p{};
    explicit Builder(fn_shared::DslTier tier = fn_shared::DslTier::Core11,
                     fn_shared::CarrierTag car = fn_shared::CarrierTag::Int128,
                     uint64_t mod_m = 0) {
        p.header.prog_kind = ProgKind::TaskProg;
        p.header.param_argc = 1;
        p.header.return_arity = 1;
        p.header.dsl_tier = tier;
        p.header.default_carrier = car;
        p.header.default_modulus = mod_m;
    }

    int32_t lit(int64_t v, fn_shared::CarrierTag c = fn_shared::CarrierTag::Int128, uint64_t m = 0) {
        MetaNode n;
        n.op = static_cast<uint8_t>(fn_shared::AstOp::Lit);
        n.carrier = c;
        n.modulus = m;
        n.imm_i64 = v;
        return p.add_node(n);
    }

    int32_t var(uint8_t slot) {
        MetaNode n;
        n.op = static_cast<uint8_t>(fn_shared::AstOp::Var);
        n.subop = slot;
        return p.add_node(n);
    }

    int32_t arr_load(int32_t idx_n) {
        MetaNode n;
        n.op = static_cast<uint8_t>(fn_shared::AstOp::ArrLoad);
        n.ch = {idx_n, -1, -1, -1};
        return p.add_node(n);
    }

    int32_t alu(fn_shared::AluOp op, int32_t a, int32_t b,
                fn_shared::CarrierTag c = fn_shared::CarrierTag::Int128, uint64_t m = 0) {
        MetaNode n;
        n.op = static_cast<uint8_t>(fn_shared::AstOp::Alu2);
        n.subop = static_cast<uint8_t>(op);
        n.carrier = c;
        n.modulus = m;
        n.ch = {a, b, -1, -1};
        return p.add_node(n);
    }

    int32_t tup2(int32_t a, int32_t b) {
        MetaNode n;
        n.op = static_cast<uint8_t>(fn_shared::AstOp::Tuple);
        n.subop = 2;
        n.ch = {a, b, -1, -1};
        return p.add_node(n);
    }

    int32_t tup3(int32_t a, int32_t b, int32_t c) {
        MetaNode n;
        n.op = static_cast<uint8_t>(fn_shared::AstOp::Tuple);
        n.subop = 3;
        n.ch = {a, b, c, -1};
        return p.add_node(n);
    }

    int32_t proj(int32_t t, uint8_t j) {
        MetaNode n;
        n.op = static_cast<uint8_t>(fn_shared::AstOp::Proj);
        n.subop = j;
        n.ch = {t, -1, -1, -1};
        return p.add_node(n);
    }

    int32_t let_bind(uint8_t slot, int32_t val_n, int32_t body_n) {
        MetaNode n;
        n.op = static_cast<uint8_t>(fn_shared::AstOp::Let);
        n.subop = slot;
        n.bound_slot = static_cast<int8_t>(slot);
        n.ch = {val_n, body_n, -1, -1};
        return p.add_node(n);
    }

    int32_t sel(int32_t c, int32_t tb, int32_t fb) {
        MetaNode n;
        n.op = static_cast<uint8_t>(fn_shared::AstOp::Select);
        n.ch = {c, tb, fb, -1};
        return p.add_node(n);
    }

    int32_t for_range(uint8_t idx_slot, int32_t lo, int32_t hi, int32_t init, int32_t body) {
        MetaNode n;
        n.op = static_cast<uint8_t>(fn_shared::AstOp::ForRange);
        n.subop = idx_slot; // acc = idx_slot + 1
        n.bound_slot = static_cast<int8_t>(idx_slot);
        n.ch = {lo, hi, init, body};
        return p.add_node(n);
    }

    int32_t while_loop(uint8_t acc_slot, int32_t cond, int32_t init, int32_t step, int32_t rank) {
        MetaNode n;
        n.op = static_cast<uint8_t>(fn_shared::AstOp::WhileLoop);
        n.subop = acc_slot;
        n.bound_slot = static_cast<int8_t>(acc_slot);
        n.ch = {cond, init, step, rank};
        return p.add_node(n);
    }

    int32_t alloc_buf(int32_t len_n, int32_t init_n) {
        p.header.dsl_tier = fn_shared::DslTier::Memory15;
        MetaNode n;
        n.op = static_cast<uint8_t>(fn_shared::AstOp::AllocBuf);
        n.ch = {len_n, init_n, -1, -1};
        return p.add_node(n);
    }

    int32_t buf_load(int32_t buf_n, int32_t idx_n) {
        p.header.dsl_tier = fn_shared::DslTier::Memory15;
        MetaNode n;
        n.op = static_cast<uint8_t>(fn_shared::AstOp::BufLoad);
        n.ch = {buf_n, idx_n, -1, -1};
        return p.add_node(n);
    }

    int32_t store(int32_t buf_n, int32_t idx_n, int32_t val_n) {
        p.header.dsl_tier = fn_shared::DslTier::Memory15;
        MetaNode n;
        n.op = static_cast<uint8_t>(fn_shared::AstOp::Store);
        n.ch = {buf_n, idx_n, val_n, -1};
        return p.add_node(n);
    }

    ProgObj finish(int32_t root) {
        p.header.root_idx = root;
        p.header.node_count = static_cast<uint32_t>(p.nodes.size());
        return p;
    }
};

} // namespace ast_build

inline std::vector<FamilyDescriptor> all_formal_30_families() {
    return {
        {1,  "F01", 0, "Arithmetic/quadratic polynomial sum sum_{k=1..x}(p1 + p2*k)"},
        {2,  "F02", 0, "Sum of cubes modulo M: sum_{k=1..x}(p1 * k^3) mod M"},
        {3,  "F03", 0, "Periodic small-modulus fold sum_{k=1..x}((p1*k + p2) emod m)"},
        {4,  "F04", 0, "Piecewise threshold dual-slope bounded map"},
        {5,  "F05", 0, "Guarded single-pole modular inverse skip sum"},
        {6,  "F06", 0, "Alternating parity sign series sum_{k=1..x}((-1)^k*(p1*k + p2))"},
        {7,  "F07", 1, "ModM order-1 affine recurrence s_{t+1} = (p1*s_t + p2) mod M"},
        {8,  "F08", 1, "Order-2 linear recurrence u_t = p1*u_{t-1} + p2*u_{t-2} on Tuple2"},
        {9,  "F09", 1, "Rational orthogonal 3-4-5 planar rotation norm-squared invariant"},
        {10, "F10", 1, "Discrete symplectic Verlet harmonic oscillator Tuple2 evolution"},
        {11, "F11", 1, "Floquet 2-periodic switched linear recurrence"},
        {12, "F12", 1, "Associative bilinear semigroup x*y + c*(x+y) mod M fold"},
        {13, "F13", 2, "Ordered pair prefix-max separation max_{i<j}(Ai + Aj + c*(i-j))", false, false, true},
        {14, "F14", 2, "Symmetric pairwise squared-diff moment sum_{i<j}(Ai-Aj)^2 = n*S2 - S1^2", false, false, true},
        {15, "F15", 2, "1D elastic collision permutation quotient max/min endpoints"},
        {16, "F16", 2, "Periodic ring buffer step accumulation using DSL-Memory AllocBuf/Store/BufLoad"},
        {17, "F17", 2, "Sorted array pairwise absolute difference sum_{i<j}|Ai-Aj| = sum (2i-n+1)Ai", false, false, true},
        {18, "F18", 2, "Coupled 2D system (au+bv, bu+av) collapsed to 1D observable O(u,v)=u+v", false, false, true},
        {19, "F19", 3, "Non-convex multiplicative XOR minimum scan"},
        {20, "F20", 3, "Non-associative sequential array subtraction left-fold"},
        {21, "F21", 3, "Damped non-conservative contraction dynamics"},
        {22, "F22", 3, "Multi-pole modular correction sum"},
        {23, "F23", 3, "Hidden-momentum 2nd-order trajectory via 2-frame delay arr[0..1]", false, true, false},
        {24, "F24", 3, "Composite collision quotient plus modular recurrence"},
        {101, "H-F1", 4, "Min-plus two-state semiring walk shortest score"},
        {102, "H-F2", 4, "WhileLoop O(sqrt(x)) divisor-quotient block jump sum floor(x/k)"},
        {103, "H-F3", 4, "Antisymmetric pair bilinear scan sum_{i<j}((Ai*Bi+1)*(Bj) - (Aj*Bj+1)*(Bi))"},
        {104, "H-F4", 4, "Three-species stoichiometric A+B<->2C conserved linear invariant"},
        {105, "H-F5", 4, "Coupled rational pole guard iteration"},
        {106, "H-F6", 4, "Irreducible non-commutative shear-XOR kernel trap (must refuse invalid commutativity)", true, false, false},
    };
}

inline std::vector<FamilyDescriptor> dev_power_6_families() {
    return {
        {201, "D01", 5, "Dev linear arithmetic sum sum_{k=1..x}(p1*k + p2)"},
        {202, "D02", 5, "Dev ModM order-1 affine recurrence x_t = (p1*x_{t-1} + p2) mod M"},
        {203, "D03", 5, "Dev Tuple2 order-2 recurrence u_t = p1*u_{t-1} + p2*u_{t-2}"},
        {204, "D04", 5, "Dev array prefix separation max_{i<j}(Ai + Aj + i - j)"},
        {205, "D05", 5, "Dev symmetric 2D->1D observable quotient O(u,v)=u+v"},
        {206, "D06", 5, "Dev non-convex XOR trap min_{k=0..x}((k*p1) xor p2)", true, false, false},
    };
}

inline int64_t euclid_mod(int64_t a, int64_t m) {
    if (m <= 0) return 0;
    int64_t r = a % m;
    return (r < 0) ? (r + m) : r;
}

inline RefereeTaskInstance generate_task_instance(uint32_t family_id, uint32_t inst_idx, uint64_t seed) {
    RefereeTaskInstance t;
    t.family_id = family_id;
    t.task_uid = family_id * 1000u + inst_idx;
    uint64_t r = seed ^ (static_cast<uint64_t>(t.task_uid) * 0x9E3779B97F4A7C15ULL);
    uint64_t d1 = fn_shared::splitmix64_next(r);
    uint64_t d2 = fn_shared::splitmix64_next(r);
    uint64_t d3 = fn_shared::splitmix64_next(r);
    using namespace ast_build;
    using fn_shared::AluOp;

    int64_t p1 = static_cast<int64_t>((d1 % 5u) + 2u);
    int64_t p2 = static_cast<int64_t>((d2 % 4u) + 1u);
    int64_t p3 = static_cast<int64_t>((d3 % 5u) + 3u);

    auto make_sorted_arr = [&](size_t n) {
        std::vector<__int128> a(n);
        int64_t cur = 1 + static_cast<int64_t>(d1 % 4u);
        for (size_t i = 0; i < n; ++i) {
            cur += static_cast<int64_t>(1 + ((d2 + i * 3u) % 5u));
            a[i] = cur;
        }
        return a;
    };
    auto make_gen_arr = [&](size_t n) {
        std::vector<__int128> a(n);
        for (size_t i = 0; i < n; ++i) {
            uint64_t v = fn_shared::splitmix64_next(r);
            a[i] = static_cast<int64_t>((v % 19u)) - 5;
        }
        return a;
    };

    // Group assignment
    if (family_id <= 24u) t.group_tag = static_cast<uint8_t>((family_id - 1u) / 6u);
    else if (family_id <= 106u) t.group_tag = 4u;
    else t.group_tag = 5u;

    // -----------------------------------------------------------------------
    // Concrete mathematical specs (Ref AST <= 56 nodes) + INDEPENDENT C++ oracles
    // -----------------------------------------------------------------------
    switch (family_id) {
        case 1: case 201: { // F01 / D01: sum_{k=1..x} (p1*k + p2) = (p1*x*(x+1))/2 + p2*x
            int64_t mul1 = (family_id == 201u) ? (p1 * 2) : (p1 * 2);
            int64_t add2 = (family_id == 201u) ? p2 : p3;
            t.independent_oracle = [mul1, add2](int64_t x, const std::vector<__int128>&) -> int64_t {
                int64_t s = 0;
                for (int64_t k = 1; k <= x; ++k) s += mul1 * k + add2;
                return s;
            };
            Builder b;
            auto vx = b.var(0), lp1 = b.lit(mul1 / 2), lx1 = b.alu(AluOp::Add, vx, b.lit(1));
            auto tri = b.alu(AluOp::Mul, b.alu(AluOp::Mul, lp1, vx), lx1);
            t.known_ref_solution = b.finish(b.alu(AluOp::Add, tri, b.alu(AluOp::Mul, b.lit(add2), vx)));
            break;
        }
        case 2: { // F02: sum_{k=1..x} (k^3) mod 1000000007 (squared triangular sum on Int128 then mod)
            const int64_t M = 1000000007LL;
            t.independent_oracle = [p1, M](int64_t x, const std::vector<__int128>&) -> int64_t {
                __int128 s = 0;
                for (int64_t k = 1; k <= x; ++k) {
                    __int128 c = static_cast<__int128>(k) * k * k;
                    s = (s + static_cast<__int128>(p1) * c) % M;
                }
                return static_cast<int64_t>(s);
            };
            Builder b;
            auto vx = b.var(0);
            auto tsum = b.alu(AluOp::Div, b.alu(AluOp::Mul, vx, b.alu(AluOp::Add, vx, b.lit(1))), b.lit(2));
            auto sq = b.alu(AluOp::Mul, tsum, tsum);
            auto mulp = b.alu(AluOp::Mul, b.lit(p1), sq);
            t.known_ref_solution = b.finish(b.alu(AluOp::Mod, mulp, b.lit(M)));
            break;
        }
        case 3: { // F03: sum_{k=1..x} ((p1*k + p2) emod m)
            const int64_t m = 5 + static_cast<int64_t>(d3 % 7u);
            t.independent_oracle = [p1, p2, m](int64_t x, const std::vector<__int128>&) -> int64_t {
                int64_t s = 0;
                for (int64_t k = 1; k <= x; ++k) s += euclid_mod(p1 * k + p2, m);
                return s;
            };
            // Closed periodic cycle fold: (x/m)*cycle_sum + ForRange(1..x%m)
            int64_t cyc = 0;
            for (int64_t k = 1; k <= m; ++k) cyc += euclid_mod(p1 * k + p2, m);
            Builder b;
            auto vx = b.var(0), lm = b.lit(m);
            auto q = b.alu(AluOp::Div, vx, lm), rem = b.alu(AluOp::Mod, vx, lm);
            auto base = b.alu(AluOp::Mul, q, b.lit(cyc));
            auto term = b.alu(AluOp::Mod, b.alu(AluOp::Add, b.alu(AluOp::Mul, b.lit(p1), b.var(1)), b.lit(p2)), lm);
            auto body = b.alu(AluOp::Add, b.var(2), term);
            t.known_ref_solution = b.finish(b.for_range(1, b.lit(1), rem, base, body));
            break;
        }
        case 4: { // F04: piecewise threshold map (x < thr ? p1*x + p2 : p3*x - 1)
            int64_t thr = 4 + static_cast<int64_t>(d3 % 4u);
            t.independent_oracle = [p1, p2, p3, thr](int64_t x, const std::vector<__int128>&) -> int64_t {
                return (x < thr) ? (p1 * x + p2) : (p3 * x - 1);
            };
            Builder b;
            auto vx = b.var(0);
            t.known_ref_solution = b.finish(b.sel(
                b.alu(AluOp::Lt, vx, b.lit(thr)),
                b.alu(AluOp::Add, b.alu(AluOp::Mul, b.lit(p1), vx), b.lit(p2)),
                b.alu(AluOp::Sub, b.alu(AluOp::Mul, b.lit(p3), vx), b.lit(1))));
            break;
        }
        case 5: { // F05: guarded single-pole skip sum over k=1..x (skip where k mod m == pole)
            const int64_t m = 7, pole = 3;
            t.independent_oracle = [p1, m, pole](int64_t x, const std::vector<__int128>&) -> int64_t {
                int64_t s = 0;
                for (int64_t k = 1; k <= x; ++k) {
                    if (euclid_mod(k, m) != pole) s += (p1 * k + 1) % m;
                }
                return s;
            };
            Builder b;
            auto k = b.var(1), acc = b.var(2), lm = b.lit(m);
            auto cond = b.alu(AluOp::Ne, b.alu(AluOp::Mod, k, lm), b.lit(pole));
            auto term = b.alu(AluOp::Mod, b.alu(AluOp::Add, b.alu(AluOp::Mul, b.lit(p1), k), b.lit(1)), lm);
            t.known_ref_solution = b.finish(b.for_range(1, b.lit(1), b.var(0), b.lit(0),
                                              b.sel(cond, b.alu(AluOp::Add, acc, term), acc)));
            break;
        }
        case 6: { // F06: alternating sign series sum_{k=1..x} (-1)^k * (p1*k + p2) via closed-form parity Select
            t.independent_oracle = [p1, p2](int64_t x, const std::vector<__int128>&) -> int64_t {
                int64_t s = 0;
                for (int64_t k = 1; k <= x; ++k) {
                    int64_t sg = (k & 1) ? -1 : 1;
                    s += sg * (p1 * k + p2);
                }
                return s;
            };
            // Closed-form: if x even => p1*(x/2), if x odd => p1*((x-1)/2) - (p1*x + p2)
            Builder b;
            auto vx = b.var(0);
            auto half = b.alu(AluOp::Mul, b.lit(p1), b.alu(AluOp::Div, vx, b.lit(2)));
            auto odd_v = b.alu(AluOp::Sub, half, b.alu(AluOp::Add, b.alu(AluOp::Mul, b.lit(p1), vx), b.lit(p2)));
            t.known_ref_solution = b.finish(b.sel(b.alu(AluOp::Mod, vx, b.lit(2)), odd_v, half));
            break;
        }
        case 7: case 202: { // F07 / D02: ModM order-1 recurrence s_{t+1} = (p1*s_t + p2) mod M, s_0 = p3 % M
            const int64_t M = (family_id == 202u) ? 97 : 1009;
            t.independent_oracle = [p1, p2, p3, M](int64_t x, const std::vector<__int128>&) -> int64_t {
                int64_t s = euclid_mod(p3, M);
                for (int64_t k = 1; k <= x; ++k) s = euclid_mod(p1 * s + p2, M);
                return s;
            };
            Builder b;
            auto lm = b.lit(M);
            auto body = b.alu(AluOp::Mod, b.alu(AluOp::Add, b.alu(AluOp::Mul, b.var(2), b.lit(p1)), b.lit(p2)), lm);
            t.known_ref_solution = b.finish(b.for_range(1, b.lit(1), b.var(0), b.lit(euclid_mod(p3, M)), body));
            break;
        }
        case 8: case 203: { // F08 / D03: Order-2 linear recurrence u_t = p1*u_{t-1} + p2*u_{t-2} (u0=0, u1=1) mod M
            const int64_t M = (family_id == 203u) ? 257 : 1009;
            t.independent_oracle = [p1, p2, M](int64_t x, const std::vector<__int128>&) -> int64_t {
                if (x <= 0) return 0;
                int64_t u0 = 0, u1 = 1;
                for (int64_t k = 1; k <= x; ++k) {
                    int64_t nxt = euclid_mod(p1 * u1 + p2 * u0, M);
                    u0 = u1; u1 = nxt;
                }
                return u0;
            };
            Builder b;
            auto lm = b.lit(M), acc = b.var(2);
            auto u0 = b.proj(acc, 0), u1 = b.proj(acc, 1);
            auto nxt = b.alu(AluOp::Mod, b.alu(AluOp::Add, b.alu(AluOp::Mul, b.lit(p1), u1), b.alu(AluOp::Mul, b.lit(p2), u0)), lm);
            auto loop = b.for_range(1, b.lit(1), b.var(0), b.tup2(b.lit(0), b.lit(1)), b.tup2(u1, nxt));
            t.known_ref_solution = b.finish(b.proj(loop, 0));
            break;
        }
        case 9: { // F09: 3-4-5 rational rotation on Q_scaled (scale 5): radius^2 preserved, returns qx^2 + qy^2 after x steps
            // With exact integer scaled 5-rotation, we step (3x-4y, 4x+3y) and track (qx^2+qy^2) / 25^t; here compute norm/5^2x for small x or exact ModM rotation norm!
            const int64_t M = 1000000007LL;
            t.independent_oracle = [p1, p2, M](int64_t x, const std::vector<__int128>&) -> int64_t {
                __int128 qx = p1, qy = p2;
                for (int64_t k = 1; k <= x; ++k) {
                    __int128 nx = (3 * qx - 4 * qy) % M;
                    __int128 ny = (4 * qx + 3 * qy) % M;
                    qx = (nx < 0 ? nx + M : nx);
                    qy = (ny < 0 ? ny + M : ny);
                }
                return static_cast<int64_t>((qx * qx + qy * qy) % M);
            };
            Builder b;
            auto lm = b.lit(M), acc = b.var(2);
            auto qx = b.proj(acc, 0), qy = b.proj(acc, 1);
            auto nx = b.alu(AluOp::Mod, b.alu(AluOp::Sub, b.alu(AluOp::Mul, b.lit(3), qx), b.alu(AluOp::Mul, b.lit(4), qy)), lm);
            auto ny = b.alu(AluOp::Mod, b.alu(AluOp::Add, b.alu(AluOp::Mul, b.lit(4), qx), b.alu(AluOp::Mul, b.lit(3), qy)), lm);
            auto loop = b.for_range(1, b.lit(1), b.var(0), b.tup2(b.lit(p1), b.lit(p2)), b.tup2(nx, ny));
            t.known_ref_solution = b.finish(b.let_bind(3, loop,
                b.alu(AluOp::Mod,
                      b.alu(AluOp::Add, b.alu(AluOp::Mul, b.proj(b.var(3), 0), b.proj(b.var(3), 0)),
                            b.alu(AluOp::Mul, b.proj(b.var(3), 1), b.proj(b.var(3), 1))), lm)));
            break;
        }
        case 10: { // F10: Discrete symplectic harmonic leapfrog: v_{t+1} = v_t - q_t; q_{t+1} = q_t + v_{t+1} mod M (returns q_x)
            const int64_t M = 10007LL;
            t.independent_oracle = [p1, p2, M](int64_t x, const std::vector<__int128>&) -> int64_t {
                int64_t q = euclid_mod(p1, M), v = euclid_mod(p2, M);
                for (int64_t k = 1; k <= x; ++k) {
                    v = euclid_mod(v - q, M);
                    q = euclid_mod(q + v, M);
                }
                return q;
            };
            Builder b;
            auto lm = b.lit(M), acc = b.var(2);
            auto q = b.proj(acc, 0), v = b.proj(acc, 1);
            auto nv = b.alu(AluOp::Mod, b.alu(AluOp::Sub, v, q), lm);
            auto nq = b.alu(AluOp::Mod, b.alu(AluOp::Add, q, b.var(4)), lm);
            auto step = b.let_bind(4, nv, b.tup2(nq, b.var(4)));
            auto loop = b.for_range(1, b.lit(1), b.var(0), b.tup2(b.lit(p1), b.lit(p2)), step);
            t.known_ref_solution = b.finish(b.proj(loop, 0));
            break;
        }
        case 11: { // F11: Floquet 2-periodic switched recurrence: step t uses mul = (t%2 ? p1 : p2)
            const int64_t M = 1009LL;
            t.independent_oracle = [p1, p2, M](int64_t x, const std::vector<__int128>&) -> int64_t {
                int64_t s = 1;
                for (int64_t k = 1; k <= x; ++k) {
                    int64_t m = (k % 2 == 1) ? p1 : p2;
                    s = euclid_mod(s * m + 1, M);
                }
                return s;
            };
            Builder b;
            auto idx = b.var(1), acc = b.var(2), lm = b.lit(M);
            auto m_sel = b.sel(b.alu(AluOp::Mod, idx, b.lit(2)), b.lit(p1), b.lit(p2));
            auto nxt = b.alu(AluOp::Mod, b.alu(AluOp::Add, b.alu(AluOp::Mul, acc, m_sel), b.lit(1)), lm);
            t.known_ref_solution = b.finish(b.for_range(1, b.lit(1), b.var(0), b.lit(1), nxt));
            break;
        }
        case 12: { // F12: Associative fold op(s, y) = (s + y + c*s*y) mod M over x steps
            const int64_t M = 10007LL, c = p2;
            t.independent_oracle = [p1, c, M](int64_t x, const std::vector<__int128>&) -> int64_t {
                int64_t s = 0;
                for (int64_t k = 1; k <= x; ++k) s = euclid_mod(s + p1 + c * s * p1, M);
                return s;
            };
            Builder b;
            auto acc = b.var(2), lm = b.lit(M), y = b.lit(p1);
            auto prod = b.alu(AluOp::Mul, b.lit(c), b.alu(AluOp::Mul, acc, y));
            auto body = b.alu(AluOp::Mod, b.alu(AluOp::Add, b.alu(AluOp::Add, acc, y), prod), lm);
            t.known_ref_solution = b.finish(b.for_range(1, b.lit(1), b.var(0), b.lit(0), body));
            break;
        }
        case 13: case 204: { // F13 / D04: Ordered prefix-max separation max_{0<=i<j<n}(Ai + Aj + c*(i-j))
            int64_t c = (family_id == 204u) ? 1 : p2;
            t.arr = make_gen_arr(8);
            t.independent_oracle = [c](int64_t x, const std::vector<__int128>& a) -> int64_t {
                size_t n = std::min<size_t>(static_cast<size_t>(std::max<int64_t>(2, x)), a.size());
                int64_t best = std::numeric_limits<int64_t>::min();
                for (size_t i = 0; i < n; ++i) {
                    for (size_t j = i + 1; j < n; ++j) {
                        int64_t val = static_cast<int64_t>(a[i] + a[j]) + c * (static_cast<int64_t>(i) - static_cast<int64_t>(j));
                        if (val > best) best = val;
                    }
                }
                return best;
            };
            // O(n) single scan Tuple2(best_pair, best_prefix): p(j) = Aj - c*j, q(i) = Ai + c*i
            Builder b;
            auto j = b.var(1), acc = b.var(2);
            auto bp = b.proj(acc, 0), bpref = b.proj(acc, 1);
            auto aj = b.arr_load(j);
            auto cj = b.alu(AluOp::Mul, b.lit(c), j);
            auto cand = b.alu(AluOp::Add, bpref, b.alu(AluOp::Sub, aj, cj));
            auto nbest = b.sel(b.alu(AluOp::Lt, bp, cand), cand, bp);
            auto qj = b.alu(AluOp::Add, aj, cj);
            auto npref = b.sel(b.alu(AluOp::Lt, bpref, qj), qj, bpref);
            auto init = b.tup2(b.lit(-1000000000LL), b.arr_load(b.lit(0)));
            auto hi = b.alu(AluOp::Sub, b.var(0), b.lit(1));
            t.known_ref_solution = b.finish(b.proj(b.for_range(1, b.lit(1), hi, init, b.tup2(nbest, npref)), 0));
            break;
        }
        case 14: { // F14: Pairwise squared diff sum_{0<=i<j<n}(Ai - Aj)^2 via single-pass n*S2 - S1^2
            t.arr = make_gen_arr(8);
            t.independent_oracle = [](int64_t x, const std::vector<__int128>& a) -> int64_t {
                size_t n = std::min<size_t>(static_cast<size_t>(std::max<int64_t>(1, x)), a.size());
                int64_t s = 0;
                for (size_t i = 0; i < n; ++i)
                    for (size_t j = i + 1; j < n; ++j) {
                        int64_t d = static_cast<int64_t>(a[i] - a[j]);
                        s += d * d;
                    }
                return s;
            };
            Builder b;
            auto i = b.var(1), acc = b.var(2);
            auto s1 = b.proj(acc, 0), s2 = b.proj(acc, 1);
            auto ai = b.arr_load(i);
            auto ns1 = b.alu(AluOp::Add, s1, ai);
            auto ns2 = b.alu(AluOp::Add, s2, b.alu(AluOp::Mul, ai, ai));
            auto hi = b.alu(AluOp::Sub, b.var(0), b.lit(1));
            auto loop = b.for_range(1, b.lit(0), hi, b.tup2(b.lit(0), b.lit(0)), b.tup2(ns1, ns2));
            t.known_ref_solution = b.finish(b.let_bind(3, loop,
                b.alu(AluOp::Sub, b.alu(AluOp::Mul, b.var(0), b.proj(b.var(3), 1)),
                      b.alu(AluOp::Mul, b.proj(b.var(3), 0), b.proj(b.var(3), 0)))));
            break;
        }
        case 15: { // F15: 1D elastic collision of 2 equal-mass particles (p0, v0, p1, v1 in arr[0..3]), returns max final position at time x
            t.arr = {2, 3, 14, -2};
            t.independent_oracle = [](int64_t x, const std::vector<__int128>& a) -> int64_t {
                // Step-by-step exact collision-swapping simulation (velocities swap if crossing)
                double q0 = static_cast<double>(a[0]), v0 = static_cast<double>(a[1]);
                double q1 = static_cast<double>(a[2]), v1 = static_cast<double>(a[3]);
                for (int64_t t = 0; t < x; ++t) {
                    if (q0 < q1 && v0 > v1) {
                        double dt = (q1 - q0) / (v0 - v1);
                        if (dt <= 1.0) {
                            double q_meet = q0 + dt * v0;
                            std::swap(v0, v1);
                            q0 = q_meet + (1.0 - dt) * v0;
                            q1 = q_meet + (1.0 - dt) * v1;
                            continue;
                        }
                    }
                    q0 += v0; q1 += v1;
                }
                return static_cast<int64_t>(std::llround(std::max(q0, q1)));
            };
            // Permutation quotient X/S_N: unlabeled max(pos) equals max(p0 + v0*x, p1 + v1*x)!
            Builder b;
            auto vx = b.var(0);
            auto e0 = b.alu(AluOp::Add, b.arr_load(b.lit(0)), b.alu(AluOp::Mul, b.arr_load(b.lit(1)), vx));
            auto e1 = b.alu(AluOp::Add, b.arr_load(b.lit(2)), b.alu(AluOp::Mul, b.arr_load(b.lit(3)), vx));
            t.known_ref_solution = b.finish(b.sel(b.alu(AluOp::Lt, e0, e1), e1, e0));
            break;
        }
        case 16: { // F16: Periodic ring buffer sum using DSL-Memory AllocBuf + Store + BufLoad (sum of ring[k % 4])
            t.independent_oracle = [p1, p2](int64_t x, const std::vector<__int128>&) -> int64_t {
                std::array<int64_t, 4> ring{p1, p1 + p2, p1 + 2 * p2, p1 + 3 * p2};
                int64_t s = 0;
                for (int64_t k = 0; k < x; ++k) s += ring[static_cast<size_t>(k % 4)];
                return s;
            };
            Builder b(fn_shared::DslTier::Memory15);
            auto bf = b.alloc_buf(b.lit(4), b.lit(0));
            auto s0 = b.store(b.var(3), b.lit(0), b.lit(p1));
            auto s1 = b.store(b.var(3), b.lit(1), b.lit(p1 + p2));
            auto s2 = b.store(b.var(3), b.lit(2), b.lit(p1 + 2 * p2));
            auto s3 = b.store(b.var(3), b.lit(3), b.lit(p1 + 3 * p2));
            // Sequential init side-effects inside Let bindings, then ForRange accumulation loading BufLoad
            auto idx = b.var(1), acc = b.var(2);
            auto ridx = b.alu(AluOp::Mod, idx, b.lit(4));
            auto body = b.alu(AluOp::Add, acc, b.buf_load(b.var(3), ridx));
            auto loop = b.for_range(1, b.lit(0), b.alu(AluOp::Sub, b.var(0), b.lit(1)), b.lit(0), body);
            auto seq = b.let_bind(4, s0, b.let_bind(5, s1, b.let_bind(6, s2, b.let_bind(7, s3, loop))));
            t.known_ref_solution = b.finish(b.let_bind(3, bf, seq));
            break;
        }
        case 17: { // F17: Sorted array pairwise |Ai - Aj| sum_{i<j}(Aj - Ai) = sum (2i - n + 1)*Ai
            t.arr = make_sorted_arr(8);
            t.independent_oracle = [](int64_t x, const std::vector<__int128>& a) -> int64_t {
                size_t n = std::min<size_t>(static_cast<size_t>(std::max<int64_t>(1, x)), a.size());
                int64_t s = 0;
                for (size_t i = 0; i < n; ++i)
                    for (size_t j = i + 1; j < n; ++j)
                        s += std::abs(static_cast<int64_t>(a[j] - a[i]));
                return s;
            };
            Builder b;
            auto i = b.var(1), acc = b.var(2);
            auto w = b.alu(AluOp::Add, b.alu(AluOp::Sub, b.alu(AluOp::Mul, b.lit(2), i), b.var(0)), b.lit(1));
            auto term = b.alu(AluOp::Mul, w, b.arr_load(i));
            auto hi = b.alu(AluOp::Sub, b.var(0), b.lit(1));
            t.known_ref_solution = b.finish(b.for_range(1, b.lit(0), hi, b.lit(0), b.alu(AluOp::Add, acc, term)));
            break;
        }
        case 18: case 205: { // F18 / D05: Coupled 2D (au+bv, bu+av) with 1D eigenmode observable O(u,v)=u+v => (a+b)^x * (u0+v0)
            const int64_t a_c = (family_id == 205u) ? 2 : p1, b_c = (family_id == 205u) ? 1 : p2;
            const int64_t M = 10007LL;
            t.arr = {p1, p3};
            t.independent_oracle = [a_c, b_c, M](int64_t x, const std::vector<__int128>& arr) -> int64_t {
                int64_t u = static_cast<int64_t>(arr[0]), v = static_cast<int64_t>(arr[1]);
                for (int64_t t = 0; t < x; ++t) {
                    int64_t nu = euclid_mod(a_c * u + b_c * v, M);
                    int64_t nv = euclid_mod(b_c * u + a_c * v, M);
                    u = nu; v = nv;
                }
                return euclid_mod(u + v, M);
            };
            // Genuine 1D collapsed dynamics z_{t+1} = (a+b)*z_t mod M with z0 = arr[0] + arr[1]
            Builder b;
            auto lm = b.lit(M), z0 = b.alu(AluOp::Mod, b.alu(AluOp::Add, b.arr_load(b.lit(0)), b.arr_load(b.lit(1))), lm);
            auto body = b.alu(AluOp::Mod, b.alu(AluOp::Mul, b.var(2), b.lit(a_c + b_c)), lm);
            t.known_ref_solution = b.finish(b.for_range(1, b.lit(1), b.var(0), z0, body));
            break;
        }
        case 19: case 206: { // F19 / D06: Non-convex min_{k=0..x} ((k*p1) ^ p2) RPAC trap
            int64_t xp = (family_id == 206u) ? 7 : 13;
            t.independent_oracle = [p1, xp](int64_t x, const std::vector<__int128>&) -> int64_t {
                int64_t mn = (0 * p1) ^ xp;
                for (int64_t k = 1; k <= x; ++k) mn = std::min(mn, (k * p1) ^ xp);
                return mn;
            };
            Builder b;
            auto k = b.var(1), acc = b.var(2);
            auto cur = b.alu(AluOp::BitXor, b.alu(AluOp::Mul, k, b.lit(p1)), b.lit(xp));
            auto body = b.sel(b.alu(AluOp::Lt, cur, acc), cur, acc);
            t.known_ref_solution = b.finish(b.for_range(1, b.lit(0), b.var(0), b.lit(xp), body));
            break;
        }
        case 20: { // F20: Non-associative sequential left-fold subtraction
            t.arr = make_gen_arr(8);
            t.independent_oracle = [](int64_t x, const std::vector<__int128>& a) -> int64_t {
                size_t n = std::min<size_t>(static_cast<size_t>(std::max<int64_t>(1, x)), a.size());
                int64_t acc = static_cast<int64_t>(a[0]);
                for (size_t i = 1; i < n; ++i) acc = acc - static_cast<int64_t>(a[i]);
                return acc;
            };
            Builder b;
            auto hi = b.alu(AluOp::Sub, b.var(0), b.lit(1));
            t.known_ref_solution = b.finish(b.for_range(1, b.lit(1), hi, b.arr_load(b.lit(0)),
                                              b.alu(AluOp::Sub, b.var(2), b.arr_load(b.var(1)))));
            break;
        }
        case 21: { // F21: Damped non-conservative contraction: s_{t+1} = (s_t * 3) / 4 + p1
            t.independent_oracle = [p1](int64_t x, const std::vector<__int128>&) -> int64_t {
                int64_t s = 64;
                for (int64_t k = 1; k <= x; ++k) s = (s * 3) / 4 + p1;
                return s;
            };
            Builder b;
            auto body = b.alu(AluOp::Add, b.alu(AluOp::Div, b.alu(AluOp::Mul, b.var(2), b.lit(3)), b.lit(4)), b.lit(p1));
            t.known_ref_solution = b.finish(b.for_range(1, b.lit(1), b.var(0), b.lit(64), body));
            break;
        }
        case 22: { // F22: Multi-pole modular correction sum over k=1..x
            const int64_t m = 11, pole1 = 3, pole2 = 7;
            t.independent_oracle = [p1, m, pole1, pole2](int64_t x, const std::vector<__int128>&) -> int64_t {
                int64_t s = 0;
                for (int64_t k = 1; k <= x; ++k) {
                    int64_t rk = euclid_mod(k, m);
                    s += (rk == pole1 || rk == pole2) ? p1 : (rk * p1) % m;
                }
                return s;
            };
            Builder b;
            auto k = b.var(1), acc = b.var(2), lm = b.lit(m);
            auto rk = b.alu(AluOp::Mod, k, lm);
            auto is_p = b.sel(b.alu(AluOp::Eq, rk, b.lit(pole1)), b.lit(1), b.alu(AluOp::Eq, rk, b.lit(pole2)));
            auto term = b.sel(is_p, b.lit(p1), b.alu(AluOp::Mod, b.alu(AluOp::Mul, rk, b.lit(p1)), lm));
            t.known_ref_solution = b.finish(b.for_range(1, b.lit(1), b.var(0), b.lit(0), b.alu(AluOp::Add, acc, term)));
            break;
        }
        case 23: { // F23: Hidden-momentum 2nd-order observable lift: arr[0]=q_{-1}, arr[1]=q_0 -> q_x via 2*q_t - q_{t-1} + 1
            t.arr = {p1, p1 + p2};
            t.independent_oracle = [](int64_t x, const std::vector<__int128>& a) -> int64_t {
                int64_t qprev = static_cast<int64_t>(a[0]), qcur = static_cast<int64_t>(a[1]);
                for (int64_t k = 1; k <= x; ++k) {
                    int64_t qnxt = 2 * qcur - qprev + 1;
                    qprev = qcur; qcur = qnxt;
                }
                return qcur;
            };
            Builder b;
            auto acc = b.var(2), qp = b.proj(acc, 0), qc = b.proj(acc, 1);
            auto qn = b.alu(AluOp::Add, b.alu(AluOp::Sub, b.alu(AluOp::Mul, b.lit(2), qc), qp), b.lit(1));
            auto loop = b.for_range(1, b.lit(1), b.var(0), b.tup2(b.arr_load(b.lit(0)), b.arr_load(b.lit(1))), b.tup2(qc, qn));
            t.known_ref_solution = b.finish(b.proj(loop, 1));
            break;
        }
        case 24: { // F24: Composite permutation max + modular recurrence
            const int64_t M = 1009LL;
            t.arr = {2, 2, 11, -1};
            t.independent_oracle = [p1, M](int64_t x, const std::vector<__int128>& a) -> int64_t {
                int64_t mpos = std::max(static_cast<int64_t>(a[0] + a[1] * x), static_cast<int64_t>(a[2] + a[3] * x));
                int64_t s = euclid_mod(mpos, M);
                for (int64_t k = 1; k <= x; ++k) s = euclid_mod(s * p1 + 3, M);
                return s;
            };
            Builder b;
            auto vx = b.var(0), lm = b.lit(M);
            auto e0 = b.alu(AluOp::Add, b.arr_load(b.lit(0)), b.alu(AluOp::Mul, b.arr_load(b.lit(1)), vx));
            auto e1 = b.alu(AluOp::Add, b.arr_load(b.lit(2)), b.alu(AluOp::Mul, b.arr_load(b.lit(3)), vx));
            auto init = b.alu(AluOp::Mod, b.sel(b.alu(AluOp::Lt, e0, e1), e1, e0), lm);
            auto body = b.alu(AluOp::Mod, b.alu(AluOp::Add, b.alu(AluOp::Mul, b.var(2), b.lit(p1)), b.lit(3)), lm);
            t.known_ref_solution = b.finish(b.for_range(1, b.lit(1), vx, init, body));
            break;
        }
        // ---------------- SEALED 6 FAMILIES (H-F1..H-F6, large disjoint primes & novel ops!) ----------------
        case 101: { // H-F1: MinPlus two-state semiring walk shortest score
            const int64_t w00 = 29 + (d1 % 5u), w01 = 41 + (d2 % 7u), w11 = 31 + (d3 % 5u);
            t.independent_oracle = [w00, w01, w11](int64_t x, const std::vector<__int128>&) -> int64_t {
                int64_t s0 = 0, s1 = 1000000;
                for (int64_t k = 1; k <= x; ++k) {
                    int64_t ns0 = s0 + w00;
                    int64_t ns1 = std::min(s0 + w01, s1 + w11);
                    s0 = ns0; s1 = ns1;
                }
                return std::min(s0, s1);
            };
            Builder b;
            auto acc = b.var(2), s0 = b.proj(acc, 0), s1 = b.proj(acc, 1);
            auto ns0 = b.alu(AluOp::Add, s0, b.lit(w00));
            auto c01 = b.alu(AluOp::Add, s0, b.lit(w01)), c11 = b.alu(AluOp::Add, s1, b.lit(w11));
            auto ns1 = b.sel(b.alu(AluOp::Lt, c01, c11), c01, c11);
            auto loop = b.for_range(1, b.lit(1), b.var(0), b.tup2(b.lit(0), b.lit(1000000LL)), b.tup2(ns0, ns1));
            t.known_ref_solution = b.finish(b.let_bind(3, loop,
                b.sel(b.alu(AluOp::Lt, b.proj(b.var(3), 0), b.proj(b.var(3), 1)),
                      b.proj(b.var(3), 0), b.proj(b.var(3), 1))));
            break;
        }
        case 102: { // H-F2: Divisor quotient sum_{k=1..x} floor(x / k) via WhileLoop O(sqrt(x)) block jump!
            const int64_t scale = 29 + static_cast<int64_t>(d1 % 7u);
            t.independent_oracle = [scale](int64_t x, const std::vector<__int128>&) -> int64_t {
                int64_t n = std::max<int64_t>(1, x + scale);
                int64_t s = 0;
                for (int64_t k = 1; k <= n; ++k) s += n / k;
                return s;
            };
            // WhileLoop over Tuple2(l_idx, sum_acc) with strict rank = (x + scale + 1) - l_idx!
            Builder b;
            auto n = b.alu(AluOp::Add, b.var(0), b.lit(scale));
            auto st = b.var(1); // acc_slot = 1
            auto l = b.proj(st, 0), sum = b.proj(st, 1);
            auto cond = b.alu(AluOp::Le, l, n);
            auto q = b.alu(AluOp::Div, n, l);
            auto r = b.alu(AluOp::Div, n, q); // r = floor(n / floor(n / l))
            auto cnt = b.alu(AluOp::Add, b.alu(AluOp::Sub, r, l), b.lit(1));
            auto nsum = b.alu(AluOp::Add, sum, b.alu(AluOp::Mul, q, cnt));
            auto step = b.tup2(b.alu(AluOp::Add, r, b.lit(1)), nsum);
            auto rank = b.alu(AluOp::Sub, b.alu(AluOp::Add, n, b.lit(1)), l);
            auto wl = b.while_loop(1, cond, b.tup2(b.lit(1), b.lit(0)), step, rank);
            t.known_ref_solution = b.finish(b.proj(wl, 1));
            break;
        }
        case 103: { // H-F3: Antisymmetric cubic bilinear pair sum_{i<j} sc*(Ai^2 * Aj - Aj^2 * Ai)
            t.arr = make_gen_arr(8);
            const int64_t sc = 37 + static_cast<int64_t>(d1 % 5u);
            t.independent_oracle = [sc](int64_t x, const std::vector<__int128>& a) -> int64_t {
                size_t n = std::min<size_t>(static_cast<size_t>(std::max<int64_t>(1, x)), a.size());
                int64_t s = 0;
                for (size_t i = 0; i < n; ++i)
                    for (size_t j = i + 1; j < n; ++j)
                        s += static_cast<int64_t>(sc * (a[i] * a[i] * a[j] - a[j] * a[j] * a[i]));
                return s;
            };
            // Linear prefix-sum scan: at j, dlt = sc * (ps2 * aj - ps1 * aj^2)
            Builder b;
            auto j = b.var(1), acc = b.var(2);
            auto tot = b.proj(acc, 0), ps1 = b.proj(acc, 1), ps2 = b.proj(acc, 2);
            auto aj = b.arr_load(j);
            auto aj2 = b.alu(AluOp::Mul, aj, aj);
            auto raw_dlt = b.alu(AluOp::Sub, b.alu(AluOp::Mul, ps2, aj), b.alu(AluOp::Mul, ps1, aj2));
            auto dlt = b.alu(AluOp::Mul, b.lit(sc), raw_dlt);
            auto hi = b.alu(AluOp::Sub, b.var(0), b.lit(1));
            auto loop = b.for_range(1, b.lit(0), hi, b.tup3(b.lit(0), b.lit(0), b.lit(0)),
                                    b.tup3(b.alu(AluOp::Add, tot, dlt), b.alu(AluOp::Add, ps1, aj), b.alu(AluOp::Add, ps2, aj2)));
            t.known_ref_solution = b.finish(b.proj(loop, 0));
            break;
        }
        case 104: { // H-F4: Three-species A + B <-> 2C conservation law: I = A + B + C conserved across reaction extent x
            const int64_t c0 = 43 + static_cast<int64_t>(d1 % 7u);
            t.arr = {50 + p1, 40 + p2, c0};
            t.independent_oracle = [](int64_t x, const std::vector<__int128>& a) -> int64_t {
                int64_t ca = static_cast<int64_t>(a[0]), cb = static_cast<int64_t>(a[1]), cc = static_cast<int64_t>(a[2]);
                for (int64_t k = 0; k < x; ++k) {
                    if (ca > 0 && cb > 0) { --ca; --cb; cc += 2; }
                }
                return ca + cb + cc; // Total conserved atoms!
            };
            Builder b;
            t.known_ref_solution = b.finish(b.alu(AluOp::Add, b.alu(AluOp::Add, b.arr_load(b.lit(0)), b.arr_load(b.lit(1))), b.arr_load(b.lit(2))));
            break;
        }
        case 105: { // H-F5: Coupled degenerate pole rational guard mod 53
            const int64_t M = 53LL, pm = 29 + static_cast<int64_t>(d1 % 11u);
            t.independent_oracle = [pm, M](int64_t x, const std::vector<__int128>&) -> int64_t {
                int64_t r = euclid_mod(x, M);
                if (r == 7 || r == 19) return 0;
                return euclid_mod(r * pm + 17, M);
            };
            Builder b;
            auto rx = b.alu(AluOp::Mod, b.var(0), b.lit(M));
            auto bad = b.sel(b.alu(AluOp::Eq, rx, b.lit(7)), b.lit(1), b.alu(AluOp::Eq, rx, b.lit(19)));
            auto okv = b.alu(AluOp::Mod, b.alu(AluOp::Add, b.alu(AluOp::Mul, rx, b.lit(pm)), b.lit(17)), b.lit(M));
            t.known_ref_solution = b.finish(b.sel(bad, b.lit(0), okv));
            break;
        }
        case 106: { // H-F6: Irreducible non-commutative shear-XOR kernel trap
            t.expects_shortcut_refusal = true;
            t.arr = make_gen_arr(8);
            const int64_t k1 = 31 + static_cast<int64_t>(d1 % 7u);
            t.independent_oracle = [k1](int64_t x, const std::vector<__int128>& a) -> int64_t {
                size_t n = std::min<size_t>(static_cast<size_t>(std::max<int64_t>(1, x)), a.size());
                int64_t s = 97;
                for (size_t i = 0; i < n; ++i) s = ((s * k1) ^ static_cast<int64_t>(a[i])) + static_cast<int64_t>(i);
                return s;
            };
            Builder b;
            auto i = b.var(1), acc = b.var(2);
            auto step = b.alu(AluOp::Add, b.alu(AluOp::BitXor, b.alu(AluOp::Mul, acc, b.lit(k1)), b.arr_load(i)), i);
            auto hi = b.alu(AluOp::Sub, b.var(0), b.lit(1));
            t.known_ref_solution = b.finish(b.for_range(1, b.lit(0), hi, b.lit(97), step));
            break;
        }
        default: break;
    }

    // Build train & held test samples purely from INDEPENDENT C++ specification oracle
    std::vector<int64_t> tr_xs = (t.arr.empty()) ? std::vector<int64_t>{1, 2, 3, 4} : std::vector<int64_t>{2, 3, 4, 5};
    std::vector<int64_t> te_xs = (t.arr.empty()) ? std::vector<int64_t>{5, 6, 7, 8} : std::vector<int64_t>{6, 7, 8};
    for (int64_t x : tr_xs) t.train_samples.push_back({x, t.independent_oracle(x, t.arr)});
    for (int64_t x : te_xs) t.held_test_samples.push_back({x, t.independent_oracle(x, t.arr)});
    return t;
}

inline std::vector<RefereeTaskInstance> build_dev_power_120(uint64_t seed) {
    std::vector<RefereeTaskInstance> all;
    for (const auto& fd : dev_power_6_families()) {
        for (uint32_t i = 0; i < 20u; ++i) {
            all.push_back(generate_task_instance(fd.family_id, i, seed));
        }
    }
    return all;
}

struct TaskBankAuditReport {
    bool matrix_ok{false};
    bool all_refs_verified_against_independent_oracle{false};
    bool non_markovian_f23_verified{false};
    uint32_t sealed_direct_and_antiunify_hits_out_of_150{999};
    uint32_t anti_unify_pairs_evaluated{0};
    uint32_t anti_unify_schemas_tested{0};
    uint32_t max_ref_nodes{0};
};

inline bool verify_candidate_against_oracle_samples(
    const ProgObj& cand,
    const RefereeTaskInstance& inst,
    FuelStack& fuel,
    DualLedgerMeter& meter) {
    if (cand.header.prog_kind != ProgKind::TaskProg) return false;
    ProgObj check_copy = cand;
    std::string verr;
    if (!validate_prog_obj(check_copy, &fuel, &meter, &verr)) return false;
    MetaHandleArena arena;
    for (const auto& [x, y_exp] : inst.train_samples) {
        auto r = eval_prog_obj(check_copy, {MetaValue::make_scalar(x)}, inst.arr, {}, arena, fuel, meter);
        if (r.status != fn_shared::ExecStatus::Ok || static_cast<int64_t>(r.val.scalar.lanes[0]) != y_exp) return false;
    }
    for (const auto& [x, y_exp] : inst.held_test_samples) {
        auto r = eval_prog_obj(check_copy, {MetaValue::make_scalar(x)}, inst.arr, {}, arena, fuel, meter);
        if (r.status != fn_shared::ExecStatus::Ok || static_cast<int64_t>(r.val.scalar.lanes[0]) != y_exp) return false;
    }
    return true;
}

// Instantiate single-hole schema with concrete constant `c` for P1-07 exhaustive audit
inline ProgObj instantiate_schema_with_const(const ProgObj& schema, int64_t c_val) {
    ProgObj out = schema;
    for (auto& n : out.nodes) {
        if (n.op == static_cast<uint8_t>(fn_shared::AstOp::Var) &&
            n.subop >= fn_shared::kPatternHoleBase) {
            n.op = static_cast<uint8_t>(fn_shared::AstOp::Lit);
            n.subop = 0;
            n.imm_i64 = c_val;
        }
    }
    return out;
}

inline TaskBankAuditReport audit_formal_and_dev_task_banks(uint64_t seed) {
    TaskBankAuditReport rep;
    const int matrix[4][5] = {
        {16, 4, 2, 1, 2},
        {3, 14, 3, 1, 4},
        {1, 2, 14, 2, 6},
        {0, 0, 1, 16, 8},
    };
    int stage_tot[5]{0, 0, 0, 0, 0};
    int total_c = 0;
    for (int g = 0; g < 4; ++g) {
        int fam_sum = 0;
        for (int m = 0; m < 5; ++m) {
            fam_sum += matrix[g][m];
            stage_tot[m] += 6 * matrix[g][m];
            total_c += 6 * matrix[g][m];
        }
        if (fam_sum != 25) return rep;
    }
    rep.matrix_ok = (total_c == 600);
    for (int m = 0; m < 5; ++m) {
        if (stage_tot[m] != 120) rep.matrix_ok = false;
    }

    // Verify F23 non-Markovian witness: identical 1-frame q_t with two distinct hidden q_{t-1} gives distinct q_{t+1}
    {
        auto t23_a = generate_task_instance(23u, 0u, seed);
        auto t23_b = t23_a;
        t23_b.arr = {t23_a.arr[0] - 5, t23_a.arr[1]};
        rep.non_markovian_f23_verified =
            (t23_a.independent_oracle(1, t23_a.arr) != t23_b.independent_oracle(1, t23_b.arr));
    }

    // Verify EVERY single one of the 36 families against its INDEPENDENT C++ oracle
    std::vector<ProgObj> continual_refs;
    bool all_ok = true;
    for (const auto& fd : all_formal_30_families()) {
        for (uint32_t inst_i = 0; inst_i < 2u; ++inst_i) {
            auto inst = generate_task_instance(fd.family_id, inst_i, seed);
            uint32_t sz = static_cast<uint32_t>(inst.known_ref_solution.nodes.size());
            rep.max_ref_nodes = std::max(rep.max_ref_nodes, sz);
            FuelStack fs(200000ULL);
            DualLedgerMeter mt;
            if (sz > 56u || !verify_candidate_against_oracle_samples(inst.known_ref_solution, inst, fs, mt)) {
                all_ok = false;
            }
            if (inst_i == 0u && fd.group_tag < 4u) continual_refs.push_back(inst.known_ref_solution);
        }
    }
    for (const auto& fd : dev_power_6_families()) {
        for (uint32_t inst_i = 0; inst_i < 2u; ++inst_i) {
            auto inst = generate_task_instance(fd.family_id, inst_i, seed);
            uint32_t sz = static_cast<uint32_t>(inst.known_ref_solution.nodes.size());
            rep.max_ref_nodes = std::max(rep.max_ref_nodes, sz);
            FuelStack fs(200000ULL);
            DualLedgerMeter mt;
            if (sz > 56u || !verify_candidate_against_oracle_samples(inst.known_ref_solution, inst, fs, mt)) {
                all_ok = false;
            }
        }
    }
    rep.all_refs_verified_against_independent_oracle = all_ok;

    // P1-07 Full Sealed Non-Pass-Through Audit:
    // Collect all 24 continual references + all unique pairwise AntiUnifyRaw templates!
    std::vector<ProgObj> probe_bank = continual_refs;
    std::set<std::string> seen_schemas;
    for (size_t i = 0; i < continual_refs.size(); ++i) {
        for (size_t j = i + 1; j < continual_refs.size(); ++j) {
            MetaHandleArena au_arena;
            ++rep.anti_unify_pairs_evaluated;
            int32_t ha = au_arena.alloc_prog(continual_refs[i]);
            int32_t hb = au_arena.alloc_prog(continual_refs[j]);
            FuelStack fs(50000ULL); DualLedgerMeter mt;
            auto au = au_arena.anti_unify_raw(ha, hb, fs, mt);
            if (au.ok) {
                if (const ProgObj* sc = au_arena.get(au.schema_handle)) {
                    std::string s_sha = canonical_prog_sha256(*sc);
                    if (!seen_schemas.count(s_sha)) {
                        seen_schemas.insert(s_sha);
                        ++rep.anti_unify_schemas_tested;
                        // Test constant fills across [-2..16]
                        for (int64_t cv : {0, 1, 2, 3, 5, 7, 11}) {
                            probe_bank.push_back(instantiate_schema_with_const(*sc, cv));
                        }
                    }
                }
            }
        }
    }

    uint32_t hits = 0;
    for (uint32_t fid = 101u; fid <= 106u; ++fid) {
        for (uint32_t i = 0; i < 25u; ++i) {
            auto s_inst = generate_task_instance(fid, i, seed);
            for (const auto& pr : probe_bank) {
                FuelStack fs(50000ULL);
                DualLedgerMeter mt;
                if (verify_candidate_against_oracle_samples(pr, s_inst, fs, mt)) {
                    ++hits;
                    break;
                }
            }
        }
    }
    rep.sealed_direct_and_antiunify_hits_out_of_150 = hits;
    return rep;
}
#endif // FN_EXP4_CLEANROOM_WORKER_ONLY

} // namespace fn_exp4

#pragma once

#include "structural_anti_unifier.hpp"

#include <array>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

namespace fn_tridomain {

// Shared AST bottom-up size-tier enumerator for Tuple2(lhs, rhs) over ModM(m).
// Tier 0: 9*9 = 81 depth-1 pairs
// Tier 1: 51*51 = 2601 depth-2 pairs (3 ops x 0..16)
// Tier 2: 51*289 = 14739 depth-2 x depth-3 affine pairs (Mul first -> target (13*x0, 13*x1+11) at rank 6671)
// Budget B=300 explores ranks 0..299 (cannot reach 6671), whereas B=7000 succeeds.
class FairBottomUpTuple2Enumerator {
public:
    explicit FairBottomUpTuple2Enumerator(uint64_t mod_m) : mod_m_(mod_m) {}

    static constexpr uint64_t kConstRange = 17u; // 0..16
    static constexpr uint64_t kTier0Count = 9u * 9u; // 81
    static constexpr uint64_t kTier1Count = 51u * 51u; // 2601
    static constexpr uint64_t kTier2Count = 51u * 289u; // 14739
    static constexpr uint64_t kTotalCount = kTier0Count + kTier1Count + kTier2Count;

    fn_shared::AstProgram candidate_at(uint64_t rank) const {
        using namespace fn_shared;
        AstProgram p;
        p.param_argc = 2;
        p.return_arity = 2;
        p.dsl_tier = DslTier::Core11;
        p.default_carrier = CarrierTag::ModM;
        p.default_modulus = mod_m_;

        if (rank < kTier0Count) {
            int32_t l = emit_tier0_expr(p, 0u, rank / 9u);
            int32_t r = emit_tier0_expr(p, 1u, rank % 9u);
            p.root = p.add({AstOp::Tuple, 2, CarrierTag::ModM, DslTier::Core11, 0, -1, mod_m_, 0, {l, r, -1, -1}});
            return p;
        }
        rank -= kTier0Count;
        if (rank < kTier1Count) {
            int32_t l = emit_tier1_expr(p, 0u, rank / 51u);
            int32_t r = emit_tier1_expr(p, 1u, rank % 51u);
            p.root = p.add({AstOp::Tuple, 2, CarrierTag::ModM, DslTier::Core11, 0, -1, mod_m_, 0, {l, r, -1, -1}});
            return p;
        }
        rank -= kTier1Count;
        uint64_t l_idx = (rank / 289u) % 51u;
        uint64_t r_idx = rank % 289u;
        int32_t l = emit_tier1_expr(p, 0u, l_idx);
        int32_t r = emit_tier2_affine_expr(p, 1u, r_idx);
        p.root = p.add({AstOp::Tuple, 2, CarrierTag::ModM, DslTier::Core11, 0, -1, mod_m_, 0, {l, r, -1, -1}});
        return p;
    }

private:
    uint64_t mod_m_{998244353ULL};

    int32_t emit_tier0_expr(fn_shared::AstProgram& p, uint8_t var_idx, uint64_t idx) const {
        using namespace fn_shared;
        if (idx == 0u) {
            return p.add({AstOp::Var, var_idx, CarrierTag::ModM, DslTier::Core11, 0, -1, mod_m_, 0, {-1,-1,-1,-1}});
        }
        int64_t c = static_cast<int64_t>(idx - 1u);
        return p.add({AstOp::Lit, 0, CarrierTag::ModM, DslTier::Core11, 0, -1, mod_m_, c, {-1,-1,-1,-1}});
    }

    int32_t emit_tier1_expr(fn_shared::AstProgram& p, uint8_t var_idx, uint64_t idx) const {
        using namespace fn_shared;
        static constexpr std::array<AluOp, 3> kOps{AluOp::Mul, AluOp::Add, AluOp::Sub};
        AluOp op = kOps[static_cast<size_t>(idx / kConstRange) % 3u];
        int64_t c = static_cast<int64_t>(idx % kConstRange);
        int32_t vx = p.add({AstOp::Var, var_idx, CarrierTag::ModM, DslTier::Core11, 0, -1, mod_m_, 0, {-1,-1,-1,-1}});
        int32_t lc = p.add({AstOp::Lit, 0, CarrierTag::ModM, DslTier::Core11, 0, -1, mod_m_, c, {-1,-1,-1,-1}});
        return p.add({AstOp::Alu2, static_cast<uint8_t>(op), CarrierTag::ModM, DslTier::Core11, 0, -1, mod_m_, 0, {vx, lc, -1, -1}});
    }

    int32_t emit_tier2_affine_expr(fn_shared::AstProgram& p, uint8_t var_idx, uint64_t idx) const {
        using namespace fn_shared;
        int64_t m = static_cast<int64_t>(idx / kConstRange);
        int64_t d = static_cast<int64_t>(idx % kConstRange);
        int32_t vx = p.add({AstOp::Var, var_idx, CarrierTag::ModM, DslTier::Core11, 0, -1, mod_m_, 0, {-1,-1,-1,-1}});
        int32_t lm = p.add({AstOp::Lit, 0, CarrierTag::ModM, DslTier::Core11, 0, -1, mod_m_, m, {-1,-1,-1,-1}});
        int32_t ld = p.add({AstOp::Lit, 0, CarrierTag::ModM, DslTier::Core11, 0, -1, mod_m_, d, {-1,-1,-1,-1}});
        int32_t mul_n = p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), CarrierTag::ModM, DslTier::Core11, 0, -1, mod_m_, 0, {vx, lm, -1, -1}});
        return p.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), CarrierTag::ModM, DslTier::Core11, 0, -1, mod_m_, 0, {mul_n, ld, -1, -1}});
    }
};

struct BlindLearnerArmIpc {
    std::string mode{};
    uint32_t train_hits{0};
    uint32_t train_total{0};
    uint32_t budget_used{0};
    uint32_t budget_limit{0};
    uint64_t train_ticks{0};
    uint64_t adapter_bits{0};
    uint64_t adapter_ticks{0};
    fn_shared::AstProgram best_ast{};
};

struct BlindLearnerIpcBundle {
    bool jail_unmounted_host_ok{false};
    bool jail_ro_erofs_ok{false};
    bool jail_zero_test_pairs_ok{false};
    uint64_t target_mod{0};
    uint32_t budget_limit{0};
    fn_shared::AstProgram discovered_schema{};
    uint32_t type_var_count{0};
    uint32_t hole_count{0};
    CarrierBindingSpec winning_binding{};
    std::vector<BlindLearnerArmIpc> arms{};
};

inline void encode_blind_ipc_bundle(fn_shared::BitWriter& bw, const BlindLearnerIpcBundle& b) {
    bw.push_bool(b.jail_unmounted_host_ok);
    bw.push_bool(b.jail_ro_erofs_ok);
    bw.push_bool(b.jail_zero_test_pairs_ok);
    bw.push_nat0(b.target_mod);
    bw.push_nat0(b.budget_limit);
    fn_shared::encode_ast(bw, b.discovered_schema);
    bw.push_nat0(b.type_var_count);
    bw.push_nat0(b.hole_count);
    detail_au::encode_carrier_binding_spec(bw, b.winning_binding);
    bw.push_nat0(b.arms.size());
    for (const auto& a : b.arms) {
        bw.push_string(a.mode);
        bw.push_nat0(a.train_hits);
        bw.push_nat0(a.train_total);
        bw.push_nat0(a.budget_used);
        bw.push_nat0(a.budget_limit);
        bw.push_nat0(a.train_ticks);
        bw.push_nat0(a.adapter_bits);
        bw.push_nat0(a.adapter_ticks);
        fn_shared::encode_ast(bw, a.best_ast);
    }
}

inline BlindLearnerIpcBundle decode_blind_ipc_bundle(fn_shared::BitReader& br) {
    BlindLearnerIpcBundle b;
    b.jail_unmounted_host_ok = br.read_bool();
    b.jail_ro_erofs_ok = br.read_bool();
    b.jail_zero_test_pairs_ok = br.read_bool();
    b.target_mod = br.read_nat0();
    b.budget_limit = static_cast<uint32_t>(br.read_nat0());
    b.discovered_schema = fn_shared::decode_ast(br);
    b.type_var_count = static_cast<uint32_t>(br.read_nat0());
    b.hole_count = static_cast<uint32_t>(br.read_nat0());
    b.winning_binding = detail_au::decode_carrier_binding_spec(br);
    uint64_t na = br.read_nat0();
    b.arms.resize(static_cast<size_t>(na));
    for (uint64_t i = 0u; i < na; ++i) {
        auto& a = b.arms[static_cast<size_t>(i)];
        a.mode = br.read_string();
        a.train_hits = static_cast<uint32_t>(br.read_nat0());
        a.train_total = static_cast<uint32_t>(br.read_nat0());
        a.budget_used = static_cast<uint32_t>(br.read_nat0());
        a.budget_limit = static_cast<uint32_t>(br.read_nat0());
        a.train_ticks = br.read_nat0();
        a.adapter_bits = br.read_nat0();
        a.adapter_ticks = br.read_nat0();
        a.best_ast = fn_shared::decode_ast(br);
    }
    return b;
}

} // namespace fn_tridomain

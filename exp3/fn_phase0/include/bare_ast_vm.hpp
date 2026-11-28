#pragma once

#include "sha256_util.hpp"
#include "wide256_and_carriers.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

namespace fn_exp {

enum class AstOp : uint8_t {
    Lit       = 0,
    Var       = 1,
    ArrLoad   = 2,
    Alu2      = 3,
    Tuple     = 4,
    Proj      = 5,
    Let       = 6,
    Select    = 7,
    ForRange  = 8,
    WhileLoop = 9,
    CallOrgan = 10,
    // DSL-Memory only (with separate S00_memory_initial):
    AllocBuf  = 11,
    Store     = 12,
    BufLen    = 13,
};

enum class AluOp : uint8_t {
    Add    = 0,
    Sub    = 1,
    Mul    = 2,
    Div    = 3,
    Mod    = 4,
    BitAnd = 5,
    BitXor = 6,
    Shr    = 7,
    Lt     = 8,
    Le     = 9,
    Eq     = 10,
    Ne     = 11,
};

enum class LifecycleState : uint8_t {
    Active     = 0,
    Superseded = 1,
    KnockedOut = 2,
};

enum class ExecStatus : uint8_t {
    Ok           = 0,
    TrapOverflow = 1,
    TrapFuel     = 2,
    TrapVariant  = 3,
    TrapInvalid  = 4,
};

struct Value {
    uint8_t arity{1};
    std::array<__int128, 4> lanes{};

    static Value scalar(__int128 x) {
        Value v;
        v.arity = 1;
        v.lanes[0] = x;
        return v;
    }
    static Value tuple(std::initializer_list<__int128> xs) {
        Value v;
        v.arity = static_cast<uint8_t>(std::min<size_t>(4, xs.size()));
        size_t idx = 0;
        for (__int128 x : xs) {
            if (idx < 4) v.lanes[idx++] = x;
        }
        return v;
    }
    bool operator==(const Value& o) const {
        if (arity != o.arity) return false;
        for (uint8_t i = 0; i < arity; ++i) {
            if (lanes[i] != o.lanes[i]) return false;
        }
        return true;
    }
};

struct AstNode {
    AstOp      op{AstOp::Lit};
    uint8_t    aux{0};
    CarrierTag carrier{CarrierTag::Int128};
    DslTier    dsl_tier{DslTier::Core11};
    int32_t    organ_id{-1};
    int64_t    lit_val{0};
    std::array<int32_t, 4> ch{-1, -1, -1, -1};

    bool operator==(const AstNode& o) const {
        return op == o.op && aux == o.aux && carrier == o.carrier && dsl_tier == o.dsl_tier &&
               organ_id == o.organ_id && lit_val == o.lit_val && ch == o.ch;
    }
};

inline constexpr uint8_t kPatternHoleBase = 200;

struct AstProgram {
    std::vector<AstNode> nodes;
    int32_t root{-1};
    uint8_t param_argc{1};
    uint8_t return_arity{1};
    DslTier dsl_tier{DslTier::Core11};

    int32_t add(const AstNode& n) {
        nodes.push_back(n);
        return static_cast<int32_t>(nodes.size()) - 1;
    }
    bool operator==(const AstProgram& o) const {
        return root == o.root && param_argc == o.param_argc &&
               return_arity == o.return_arity && dsl_tier == o.dsl_tier && nodes == o.nodes;
    }
};

struct OrganPayload {
    uint32_t    id{0};
    std::string name;
    AstProgram  ast;
    std::string origin{"phase0"};
    std::string birth_stage{"S00_initial"};
    uint64_t    birth_epoch{0};
    std::string ast_sha256;
    std::string payload_sha256;
    uint64_t    code_bits{0};
    uint32_t    sufficient_axioms_mask{0};
    bool        minimal_axioms_certified{false};

    int64_t eval_i64_placeholder_safe(const int64_t* params, uint8_t argc) const;
};

struct ExecResult {
    ExecStatus status{ExecStatus::Ok};
    Value      value{};
    uint64_t   ticks{0};
    int64_t scalar_i64() const { return static_cast<int64_t>(value.lanes[0]); }
};

inline __int128 total_ediv(__int128 a, __int128 b) noexcept {
    if (b == 0) return 0;
    __int128 q = a / b;
    __int128 r = a % b;
    if (r != 0 && ((r < 0) != (b < 0))) q += (b > 0 ? -1 : 1);
    if (a - q * b < 0) q += (b > 0 ? -1 : 1);
    return q;
}

inline __int128 total_emod(__int128 a, __int128 b) noexcept {
    if (b == 0) return 0;
    return a - b * total_ediv(a, b);
}

inline bool checked_i128_add(__int128 a, __int128 b, __int128& out) noexcept {
    return !__builtin_add_overflow(a, b, &out);
}
inline bool checked_i128_sub(__int128 a, __int128 b, __int128& out) noexcept {
    return !__builtin_sub_overflow(a, b, &out);
}
inline bool checked_i128_mul(__int128 a, __int128 b, __int128& out) noexcept {
    return !__builtin_mul_overflow(a, b, &out);
}

inline ExecResult eval_node(
    const AstProgram& prog, int32_t nid,
    std::array<Value, 16>& env,
    const int64_t* arr, int32_t arr_len,
    std::vector<std::vector<__int128>>& mem_bufs,
    const std::vector<OrganPayload>* organs,
    uint64_t& fuel, uint64_t& ticks) {
    if (fuel == 0) return {ExecStatus::TrapFuel, {}, ticks};
    --fuel; ++ticks;
    if (nid < 0 || static_cast<size_t>(nid) >= prog.nodes.size()) return {ExecStatus::TrapInvalid, {}, ticks};
    const AstNode& n = prog.nodes[static_cast<size_t>(nid)];
    switch (n.op) {
        case AstOp::Lit:
            return {ExecStatus::Ok, Value::scalar(n.lit_val), ticks};
        case AstOp::Var: {
            uint8_t sl = static_cast<uint8_t>(n.aux & 0x0Fu);
            return {ExecStatus::Ok, env[sl], ticks};
        }
        case AstOp::ArrLoad: {
            auto idxr = eval_node(prog, n.ch[0], env, arr, arr_len, mem_bufs, organs, fuel, ticks);
            if (idxr.status != ExecStatus::Ok) return idxr;
            __int128 idx = idxr.value.lanes[0];
            if (!arr || idx < 0 || idx >= arr_len) return {ExecStatus::Ok, Value::scalar(0), ticks};
            return {ExecStatus::Ok, Value::scalar(arr[static_cast<size_t>(idx)]), ticks};
        }
        case AstOp::Alu2: {
            auto xr = eval_node(prog, n.ch[0], env, arr, arr_len, mem_bufs, organs, fuel, ticks);
            if (xr.status != ExecStatus::Ok) return xr;
            auto yr = eval_node(prog, n.ch[1], env, arr, arr_len, mem_bufs, organs, fuel, ticks);
            if (yr.status != ExecStatus::Ok) return yr;
            __int128 x = xr.value.lanes[0], y = yr.value.lanes[0], z = 0;
            AluOp aop = static_cast<AluOp>(n.aux);
            constexpr __int128 kI128Min = -(__int128(1) << 126) * 2;
            switch (aop) {
                case AluOp::Add: if (!checked_i128_add(x, y, z)) return {ExecStatus::TrapOverflow, {}, ticks}; break;
                case AluOp::Sub: if (!checked_i128_sub(x, y, z)) return {ExecStatus::TrapOverflow, {}, ticks}; break;
                case AluOp::Mul: if (!checked_i128_mul(x, y, z)) return {ExecStatus::TrapOverflow, {}, ticks}; break;
                case AluOp::Div:
                    if (x == kI128Min && y == -1) return {ExecStatus::TrapOverflow, {}, ticks};
                    z = total_ediv(x, y); break;
                case AluOp::Mod:
                    if (x == kI128Min && y == -1) return {ExecStatus::TrapOverflow, {}, ticks};
                    z = total_emod(x, y); break;
                case AluOp::BitAnd: z = static_cast<int64_t>(x) & static_cast<int64_t>(y); break;
                case AluOp::BitXor: z = static_cast<int64_t>(x) ^ static_cast<int64_t>(y); break;
                case AluOp::Shr:
                    if (y < 0 || y >= 64) return {ExecStatus::TrapInvalid, {}, ticks};
                    z = x >> static_cast<int>(y); break;
                case AluOp::Lt: z = (x < y) ? 1 : 0; break;
                case AluOp::Le: z = (x <= y) ? 1 : 0; break;
                case AluOp::Eq: z = (x == y) ? 1 : 0; break;
                case AluOp::Ne: z = (x != y) ? 1 : 0; break;
            }
            return {ExecStatus::Ok, Value::scalar(z), ticks};
        }
        case AstOp::Tuple: {
            Value tv;
            tv.arity = std::min<uint8_t>(4, std::max<uint8_t>(1, n.aux));
            for (uint8_t i = 0; i < tv.arity; ++i) {
                auto er = eval_node(prog, n.ch[i], env, arr, arr_len, mem_bufs, organs, fuel, ticks);
                if (er.status != ExecStatus::Ok) return er;
                tv.lanes[i] = er.value.lanes[0];
            }
            return {ExecStatus::Ok, tv, ticks};
        }
        case AstOp::Proj: {
            auto tr = eval_node(prog, n.ch[0], env, arr, arr_len, mem_bufs, organs, fuel, ticks);
            if (tr.status != ExecStatus::Ok) return tr;
            uint8_t idx = std::min<uint8_t>(3, n.aux);
            return {ExecStatus::Ok, Value::scalar(tr.value.lanes[idx]), ticks};
        }
        case AstOp::Let: {
            auto vr = eval_node(prog, n.ch[0], env, arr, arr_len, mem_bufs, organs, fuel, ticks);
            if (vr.status != ExecStatus::Ok) return vr;
            uint8_t sl = static_cast<uint8_t>(n.aux & 0x0Fu);
            auto saved = env[sl];
            env[sl] = vr.value;
            auto br = eval_node(prog, n.ch[1], env, arr, arr_len, mem_bufs, organs, fuel, ticks);
            env[sl] = saved;
            return br;
        }
        case AstOp::Select: {
            auto cr = eval_node(prog, n.ch[0], env, arr, arr_len, mem_bufs, organs, fuel, ticks);
            if (cr.status != ExecStatus::Ok) return cr;
            return eval_node(prog, (cr.value.lanes[0] != 0) ? n.ch[1] : n.ch[2], env, arr, arr_len, mem_bufs, organs, fuel, ticks);
        }
        case AstOp::ForRange: {
            auto lor = eval_node(prog, n.ch[0], env, arr, arr_len, mem_bufs, organs, fuel, ticks);
            if (lor.status != ExecStatus::Ok) return lor;
            auto hir = eval_node(prog, n.ch[1], env, arr, arr_len, mem_bufs, organs, fuel, ticks);
            if (hir.status != ExecStatus::Ok) return hir;
            auto accr = eval_node(prog, n.ch[2], env, arr, arr_len, mem_bufs, organs, fuel, ticks);
            if (accr.status != ExecStatus::Ok) return accr;
            uint8_t ivar = static_cast<uint8_t>(n.aux & 0x0Fu);
            auto saved_i = env[ivar], saved_s = env[ivar + 1];
            Value s = accr.value;
            for (__int128 iv = lor.value.lanes[0]; iv <= hir.value.lanes[0]; ++iv) {
                env[ivar] = Value::scalar(iv);
                env[ivar + 1] = s;
                auto br = eval_node(prog, n.ch[3], env, arr, arr_len, mem_bufs, organs, fuel, ticks);
                if (br.status != ExecStatus::Ok) { env[ivar] = saved_i; env[ivar + 1] = saved_s; return br; }
                s = br.value;
            }
            env[ivar] = saved_i; env[ivar + 1] = saved_s;
            return {ExecStatus::Ok, s, ticks};
        }
        case AstOp::WhileLoop: {
            auto initr = eval_node(prog, n.ch[1], env, arr, arr_len, mem_bufs, organs, fuel, ticks);
            if (initr.status != ExecStatus::Ok) return initr;
            uint8_t svar = static_cast<uint8_t>(n.aux & 0x0Fu);
            auto saved = env[svar];
            Value s = initr.value;
            for (;;) {
                env[svar] = s;
                auto cr = eval_node(prog, n.ch[0], env, arr, arr_len, mem_bufs, organs, fuel, ticks);
                if (cr.status != ExecStatus::Ok) { env[svar] = saved; return cr; }
                if (cr.value.lanes[0] == 0) break;
                auto sr = eval_node(prog, n.ch[2], env, arr, arr_len, mem_bufs, organs, fuel, ticks);
                if (sr.status != ExecStatus::Ok) { env[svar] = saved; return sr; }
                s = sr.value;
            }
            env[svar] = saved;
            return {ExecStatus::Ok, s, ticks};
        }
        case AstOp::CallOrgan: {
            if (!organs || n.organ_id < 0 || static_cast<size_t>(n.organ_id) >= organs->size()) {
                return {ExecStatus::Ok, Value::scalar(0), ticks};
            }
            std::array<Value, 16> cenv{};
            for (uint8_t i = 0; i < 4; ++i) {
                if (n.ch[i] >= 0) {
                    auto ar = eval_node(prog, n.ch[i], env, arr, arr_len, mem_bufs, organs, fuel, ticks);
                    if (ar.status != ExecStatus::Ok) return ar;
                    cenv[i] = ar.value;
                }
            }
            const AstProgram& sub = (*organs)[static_cast<size_t>(n.organ_id)].ast;
            return eval_node(sub, sub.root, cenv, arr, arr_len, mem_bufs, organs, fuel, ticks);
        }
        case AstOp::AllocBuf: {
            auto lr = eval_node(prog, n.ch[0], env, arr, arr_len, mem_bufs, organs, fuel, ticks);
            if (lr.status != ExecStatus::Ok) return lr;
            auto ir = eval_node(prog, n.ch[1], env, arr, arr_len, mem_bufs, organs, fuel, ticks);
            if (ir.status != ExecStatus::Ok) return ir;
            size_t len = static_cast<size_t>(std::clamp<__int128>(lr.value.lanes[0], 0, 1024));
            mem_bufs.emplace_back(len, ir.value.lanes[0]);
            return {ExecStatus::Ok, Value::scalar(static_cast<__int128>(mem_bufs.size() - 1)), ticks};
        }
        case AstOp::Store: {
            auto br = eval_node(prog, n.ch[0], env, arr, arr_len, mem_bufs, organs, fuel, ticks);
            if (br.status != ExecStatus::Ok) return br;
            auto ir = eval_node(prog, n.ch[1], env, arr, arr_len, mem_bufs, organs, fuel, ticks);
            if (ir.status != ExecStatus::Ok) return ir;
            auto vr = eval_node(prog, n.ch[2], env, arr, arr_len, mem_bufs, organs, fuel, ticks);
            if (vr.status != ExecStatus::Ok) return vr;
            __int128 bid = br.value.lanes[0], idx = ir.value.lanes[0];
            if (bid >= 0 && static_cast<size_t>(bid) < mem_bufs.size()) {
                auto& v = mem_bufs[static_cast<size_t>(bid)];
                if (idx >= 0 && static_cast<size_t>(idx) < v.size()) v[static_cast<size_t>(idx)] = vr.value.lanes[0];
            }
            return {ExecStatus::Ok, vr.value, ticks};
        }
        case AstOp::BufLen: {
            auto br = eval_node(prog, n.ch[0], env, arr, arr_len, mem_bufs, organs, fuel, ticks);
            if (br.status != ExecStatus::Ok) return br;
            __int128 bid = br.value.lanes[0];
            if (bid >= 0 && static_cast<size_t>(bid) < mem_bufs.size()) {
                return {ExecStatus::Ok, Value::scalar(static_cast<__int128>(mem_bufs[static_cast<size_t>(bid)].size())), ticks};
            }
            return {ExecStatus::Ok, Value::scalar(0), ticks};
        }
    }
    return {ExecStatus::TrapInvalid, {}, ticks};
}

inline ExecResult evaluate_program(
    const AstProgram& prog, const int64_t* params, uint8_t argc,
    const int64_t* arr = nullptr, int32_t arr_len = 0,
    const std::vector<OrganPayload>* organs = nullptr,
    uint64_t fuel_budget = 200000ULL) {
    std::array<Value, 16> env{};
    for (uint8_t i = 0; i < std::min<uint8_t>(argc, 8); ++i) env[i] = Value::scalar(params ? params[i] : 0);
    std::vector<std::vector<__int128>> mem_bufs;
    uint64_t fuel = fuel_budget, ticks = 0;
    return eval_node(prog, prog.root, env, arr, arr_len, mem_bufs, organs, fuel, ticks);
}

inline std::string format_ast_expr(const AstProgram& prog, int32_t nid) {
    if (nid < 0 || static_cast<size_t>(nid) >= prog.nodes.size()) return "?";
    const AstNode& n = prog.nodes[static_cast<size_t>(nid)];
    static constexpr const char* kAlu[12] = {"+", "-", "*", "/", "%", "&", "^", ">>", "<", "<=", "==", "!="};
    switch (n.op) {
        case AstOp::Lit: return std::to_string(n.lit_val);
        case AstOp::Var: return (n.aux >= kPatternHoleBase) ? ("$h" + std::to_string(n.aux - kPatternHoleBase)) : ("v" + std::to_string(n.aux));
        case AstOp::ArrLoad: return "A[" + format_ast_expr(prog, n.ch[0]) + "]";
        case AstOp::Alu2: return "(" + format_ast_expr(prog, n.ch[0]) + " " + kAlu[n.aux % 12] + " " + format_ast_expr(prog, n.ch[1]) + ")";
        case AstOp::Tuple: return "Tuple(" + std::to_string(n.aux) + ")";
        case AstOp::Proj: return "Proj[" + std::to_string(n.aux) + "](" + format_ast_expr(prog, n.ch[0]) + ")";
        case AstOp::Let: return "Let(" + format_ast_expr(prog, n.ch[0]) + ")";
        case AstOp::Select: return "If(" + format_ast_expr(prog, n.ch[0]) + ")";
        case AstOp::ForRange: return "For(" + format_ast_expr(prog, n.ch[0]) + ".." + format_ast_expr(prog, n.ch[1]) + ")";
        case AstOp::WhileLoop: return "While(" + format_ast_expr(prog, n.ch[0]) + ")";
        case AstOp::CallOrgan: return "Organ#" + std::to_string(n.organ_id);
        case AstOp::AllocBuf: return "AllocBuf(" + format_ast_expr(prog, n.ch[0]) + ")";
        case AstOp::Store: return "Store(" + format_ast_expr(prog, n.ch[0]) + "," + format_ast_expr(prog, n.ch[1]) + ")";
        case AstOp::BufLen: return "BufLen(" + format_ast_expr(prog, n.ch[0]) + ")";
    }
    return "?";
}

inline std::string compute_ast_sha256(const AstProgram& prog) {
    Sha256 h;
    h.update(&prog.root, sizeof(prog.root));
    h.update(&prog.param_argc, 1);
    h.update(&prog.return_arity, 1);
    uint8_t dt = static_cast<uint8_t>(prog.dsl_tier);
    h.update(&dt, 1);
    for (const auto& nd : prog.nodes) {
        uint8_t op = static_cast<uint8_t>(nd.op);
        uint8_t car = static_cast<uint8_t>(nd.carrier);
        h.update(&op, 1); h.update(&nd.aux, 1); h.update(&car, 1);
        h.update(&nd.organ_id, sizeof(nd.organ_id));
        h.update(&nd.lit_val, sizeof(nd.lit_val));
        h.update(nd.ch.data(), sizeof(int32_t) * 4);
    }
    return h.digest_hex();
}

inline std::string compute_organ_payload_sha256(const OrganPayload& o) {
    Sha256 h;
    h.update(&o.id, sizeof(o.id));
    h.update(o.ast_sha256);
    h.update(&o.sufficient_axioms_mask, sizeof(o.sufficient_axioms_mask));
    return h.digest_hex();
}

} // namespace fn_exp

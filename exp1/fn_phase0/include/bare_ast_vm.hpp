#pragma once

#include "sha256_util.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <iomanip>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

namespace fn_exp {

// ============================================================================
// Layer 1: Immutable Constitution (11 Unified Low-Level Typed AST Constructors + 12 ALU Ops)
// ============================================================================
enum class AstOp : uint8_t {
    Lit       = 0,  // int64 constant
    Var       = 1,  // local scalar slot (0..15) or pattern hole (>=200)
    ArrLoad   = 2,  // read-only A[idx] (oob -> 0)
    Alu2      = 3,  // 12 hardware binary ops
    Tuple     = 4,  // 2..4 scalar state bundle
    Proj      = 5,  // extract tuple component 0..3
    Let       = 6,  // local scalar binding
    Select    = 7,  // cond != 0 ? t_br : f_br
    ForRange  = 8,  // for (i = lo; i <= hi; ++i) s = body(i, s)
    WhileLoop = 9,  // while (cond(s) != 0) s = step(s) with explicit variant_ast
    CallOrgan = 10, // read-only call to committed organ payload slot
};

enum class AluOp : uint8_t {
    Add    = 0,
    Sub    = 1,
    Mul    = 2,
    Div    = 3, // totalized Euclidean quotient
    Mod    = 4, // totalized Euclidean remainder in [0, |b|)
    BitAnd = 5,
    BitXor = 6,
    Shr    = 7,
    Lt     = 8,
    Le     = 9,
    Eq     = 10,
    Ne     = 11,
};

enum class LifecycleState : uint8_t {
    Active               = 0,
    Superseded           = 1,
    KnockedOut           = 2,
    CandidateQuarantined = 3,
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
    AstOp   op{AstOp::Lit};
    uint8_t aux{0};
    int32_t organ_id{-1};
    int64_t lit_val{0};
    std::array<int32_t, 4> ch{-1, -1, -1, -1};

    bool operator==(const AstNode& o) const {
        return op == o.op && aux == o.aux && organ_id == o.organ_id &&
               lit_val == o.lit_val && ch == o.ch;
    }
};

inline constexpr uint8_t kPatternHoleBase = 200;

struct AstProgram {
    std::vector<AstNode> nodes;
    int32_t root{-1};
    uint8_t param_argc{1};
    uint8_t return_arity{1};

    int32_t add(const AstNode& n) {
        nodes.push_back(n);
        return static_cast<int32_t>(nodes.size()) - 1;
    }
    bool operator==(const AstProgram& o) const {
        return root == o.root && param_argc == o.param_argc &&
               return_arity == o.return_arity && nodes == o.nodes;
    }
};

inline std::string compute_ast_sha256(const AstProgram& p) {
    std::ostringstream os;
    os << p.root << ":" << static_cast<int>(p.param_argc) << ":" << static_cast<int>(p.return_arity) << ";";
    for (const auto& nd : p.nodes) {
        os << static_cast<int>(nd.op) << "," << static_cast<int>(nd.aux) << ","
           << nd.organ_id << "," << nd.lit_val << ","
           << nd.ch[0] << "," << nd.ch[1] << "," << nd.ch[2] << "," << nd.ch[3] << ";";
    }
    return sha256_str(os.str());
}

// ============================================================================
// Layer 2: Write-Once Immutable Organ Payload (ZERO mutable active/superseded flags!)
// ============================================================================
struct OrganPayload {
    uint32_t    id{0};
    std::string name;
    AstProgram  ast;
    uint32_t    birth_epoch{0};
    std::string birth_stage{"S00"};
    std::string birth_event_id;
    std::string origin{"synthesized"};
    std::string ast_sha256;
    std::string payload_sha256;
    uint64_t    code_bits{0};

    bool operator==(const OrganPayload& o) const {
        return id == o.id && name == o.name && ast == o.ast &&
               birth_epoch == o.birth_epoch && birth_stage == o.birth_stage &&
               birth_event_id == o.birth_event_id && origin == o.origin &&
               ast_sha256 == o.ast_sha256 && payload_sha256 == o.payload_sha256 &&
               code_bits == o.code_bits;
    }
};

inline std::string compute_organ_payload_sha256(const OrganPayload& o) {
    std::ostringstream os;
    os << o.id << "|" << o.name << "|" << o.birth_epoch << "|" << o.birth_stage << "|"
       << o.birth_event_id << "|" << o.origin << "|" << compute_ast_sha256(o.ast);
    return sha256_str(os.str());
}

// ============================================================================
// Layer 3: Write-Once Append-Only 4-Orthogonal Proof Certificate Record
// ============================================================================
struct ProofCertRecord {
    std::string cert_id;
    std::string subject_type{"organ"};
    uint32_t    subject_id{0};
    std::string ast_sha256;
    bool        semantic_cert{false};
    bool        safety_cert{false};
    bool        termination_cert{false};
    bool        resource_cert{false};
    uint64_t    resource_tick_bound{0};
    std::string domain_guard{"none"};
    std::string lean_theorem{"none"};
    bool        lean_verified{false};
    bool        cpp_diff_verified{false};
    uint32_t    issued_epoch{0};
    std::string cert_sha256;

    bool operator==(const ProofCertRecord& o) const {
        return cert_id == o.cert_id && subject_type == o.subject_type && subject_id == o.subject_id &&
               ast_sha256 == o.ast_sha256 && semantic_cert == o.semantic_cert &&
               safety_cert == o.safety_cert && termination_cert == o.termination_cert &&
               resource_cert == o.resource_cert && resource_tick_bound == o.resource_tick_bound &&
               domain_guard == o.domain_guard && lean_theorem == o.lean_theorem &&
               lean_verified == o.lean_verified && cpp_diff_verified == o.cpp_diff_verified &&
               issued_epoch == o.issued_epoch && cert_sha256 == o.cert_sha256;
    }
};

struct CanonicalCertBinding {
    uint32_t    task_idx{0};
    std::string task_spec_id;
    std::string spec_fn_name;
    std::string spec_sha256;
    int64_t     domain_lo{0};
    uint64_t    domain_hi{0};
    uint64_t    resource_tick_bound{0};
    std::string semantics_sha16;
};

inline std::string format_canonical_cert_domain_guard(const CanonicalCertBinding& b) {
    return "tidx=" + std::to_string(b.task_idx) +
           "|spec=" + b.task_spec_id + ":" + b.spec_fn_name +
           "|spec_sha256=" + b.spec_sha256 +
           "|0<=p0<=" + std::to_string(b.domain_hi) +
           "|lo=" + std::to_string(b.domain_lo) +
           "|ticks<=" + std::to_string(b.resource_tick_bound) +
           "|sem=" + b.semantics_sha16;
}

inline bool parse_canonical_cert_domain_guard(const std::string& s, CanonicalCertBinding& out) {
    auto parse_u64 = [](const std::string& tok, uint64_t& val) -> bool {
        if (tok.empty()) return false;
        for (char c : tok) {
            if (c < '0' || c > '9') return false;
        }
        try {
            size_t idx = 0;
            val = std::stoull(tok, &idx, 10);
            return idx == tok.size();
        } catch (...) {
            return false;
        }
    };
    auto parse_i64 = [](const std::string& tok, int64_t& val) -> bool {
        if (tok.empty()) return false;
        size_t start = (tok[0] == '-') ? 1 : 0;
        if (start >= tok.size()) return false;
        for (size_t i = start; i < tok.size(); ++i) {
            if (tok[i] < '0' || tok[i] > '9') return false;
        }
        try {
            size_t idx = 0;
            val = std::stoll(tok, &idx, 10);
            return idx == tok.size();
        } catch (...) {
            return false;
        }
    };
    auto is_lower_hex_exact = [](const std::string& tok, size_t nbytes) -> bool {
        if (tok.size() != nbytes) return false;
        for (char c : tok) {
            if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
        }
        return true;
    };

    std::array<std::string, 7> parts;
    size_t start = 0;
    for (size_t i = 0; i < 6; ++i) {
        size_t sep = s.find('|', start);
        if (sep == std::string::npos) return false;
        parts[i] = s.substr(start, sep - start);
        start = sep + 1;
    }
    if (s.find('|', start) != std::string::npos) return false;
    parts[6] = s.substr(start);

    if (parts[0].rfind("tidx=", 0) != 0) return false;
    uint64_t tidx64 = 0;
    if (!parse_u64(parts[0].substr(5), tidx64) ||
        tidx64 > static_cast<uint64_t>(std::numeric_limits<uint32_t>::max())) {
        return false;
    }
    out.task_idx = static_cast<uint32_t>(tidx64);

    if (parts[1].rfind("spec=", 0) != 0) return false;
    std::string spec_pair = parts[1].substr(5);
    size_t colon = spec_pair.find(':');
    if (colon == std::string::npos) return false;
    out.task_spec_id = spec_pair.substr(0, colon);
    out.spec_fn_name = spec_pair.substr(colon + 1);
    if (out.task_spec_id.empty() || out.spec_fn_name.empty()) return false;
    if (out.spec_fn_name.find(':') != std::string::npos) return false;

    if (parts[2].rfind("spec_sha256=", 0) != 0) return false;
    out.spec_sha256 = parts[2].substr(12);
    if (!is_lower_hex_exact(out.spec_sha256, 64)) return false;

    if (parts[3].rfind("0<=p0<=", 0) != 0) return false;
    if (!parse_u64(parts[3].substr(7), out.domain_hi)) return false;

    if (parts[4].rfind("lo=", 0) != 0) return false;
    if (!parse_i64(parts[4].substr(3), out.domain_lo)) return false;
    if (out.domain_lo != 0) return false;

    if (parts[5].rfind("ticks<=", 0) != 0) return false;
    if (!parse_u64(parts[5].substr(7), out.resource_tick_bound) || out.resource_tick_bound == 0) return false;

    if (parts[6].rfind("sem=", 0) != 0) return false;
    out.semantics_sha16 = parts[6].substr(4);
    if (!is_lower_hex_exact(out.semantics_sha16, 16)) return false;
    return true;
}

// ============================================================================
// Layer 4: Append-Only Lineage Edge
// ============================================================================
struct LineageEdge {
    uint32_t    seq_no{0};
    std::string event_id;
    int32_t     parent_organ_id{-1};
    int32_t     child_organ_id{0};
    std::string relation{"born"};
    uint32_t    epoch{0};

    bool operator==(const LineageEdge& o) const {
        return seq_no == o.seq_no && event_id == o.event_id &&
               parent_organ_id == o.parent_organ_id && child_organ_id == o.child_organ_id &&
               relation == o.relation && epoch == o.epoch;
    }
};

// ============================================================================
// Layer 5: Versioned CoW Active Status Index
// ============================================================================
struct ActiveStatusEntry {
    uint32_t       organ_id{0};
    LifecycleState state{LifecycleState::Active};
    int32_t        superseded_by{-1};
    uint32_t       updated_epoch{0};
    std::string    updated_by_event_id;

    bool operator==(const ActiveStatusEntry& o) const {
        return organ_id == o.organ_id && state == o.state && superseded_by == o.superseded_by &&
               updated_epoch == o.updated_epoch && updated_by_event_id == o.updated_by_event_id;
    }
};

// ============================================================================
// Layer 6: Atomic Versioned Task Routing Table
// ============================================================================
struct TaskRouteEntry {
    uint32_t    task_idx{0};
    std::string task_name;
    int32_t     active_organ_id{-1};
    int32_t     fallback_organ_id{-1};
    uint32_t    updated_epoch{0};
    std::string updated_by_event_id;

    bool operator==(const TaskRouteEntry& o) const {
        return task_idx == o.task_idx && task_name == o.task_name &&
               active_organ_id == o.active_organ_id && fallback_organ_id == o.fallback_organ_id &&
               updated_epoch == o.updated_epoch && updated_by_event_id == o.updated_by_event_id;
    }
};

// ============================================================================
// CheckedInt128 + Totalized Euclidean Division/Remainder (Zero C++ UB)
// ============================================================================
inline constexpr __int128 kI128Max =
    static_cast<__int128>((~static_cast<unsigned __int128>(0)) >> 1);
inline constexpr __int128 kI128Min = -kI128Max - 1;
inline constexpr int64_t  kSafeI64Min = -std::numeric_limits<int64_t>::max();
inline constexpr int64_t  kSafeI64Max = std::numeric_limits<int64_t>::max();

inline bool checked_add(__int128 a, __int128 b, __int128& out) noexcept {
    if ((b > 0 && a > kI128Max - b) || (b < 0 && a < kI128Min - b)) return false;
    out = a + b;
    return true;
}

inline bool checked_sub(__int128 a, __int128 b, __int128& out) noexcept {
    if ((b < 0 && a > kI128Max + b) || (b > 0 && a < kI128Min + b)) return false;
    out = a - b;
    return true;
}

inline bool checked_mul(__int128 a, __int128 b, __int128& out) noexcept {
    if (a == 0 || b == 0) { out = 0; return true; }
    if ((a == -1 && b == kI128Min) || (b == -1 && a == kI128Min)) return false;
    const bool neg = (a < 0) ^ (b < 0);
    unsigned __int128 ua = (a < 0) ? (static_cast<unsigned __int128>(-(a + 1)) + 1u)
                                   : static_cast<unsigned __int128>(a);
    unsigned __int128 ub = (b < 0) ? (static_cast<unsigned __int128>(-(b + 1)) + 1u)
                                   : static_cast<unsigned __int128>(b);
    unsigned __int128 limit = neg
        ? (static_cast<unsigned __int128>(kI128Max) + 1u)
        : static_cast<unsigned __int128>(kI128Max);
    if (ua > limit / ub) return false;
    unsigned __int128 prod = ua * ub;
    if (neg) {
        if (prod == static_cast<unsigned __int128>(kI128Max) + 1u) out = kI128Min;
        else out = -static_cast<__int128>(prod);
    } else {
        out = static_cast<__int128>(prod);
    }
    return true;
}

inline bool checked_ediv_emod(__int128 a, __int128 b, __int128& q_out, __int128& r_out) noexcept {
    if (b == 0) {
        q_out = 0;
        r_out = 0;
        return true;
    }
    if (a == kI128Min && b == -1) return false;
    __int128 q = a / b;
    __int128 r = a % b;
    if (r < 0) {
        if (b > 0) {
            r += b;
            q -= 1;
        } else {
            r -= b;
            q += 1;
        }
    }
    q_out = q;
    r_out = r;
    return true;
}

inline __int128 total_shr(__int128 a, __int128 b) noexcept {
    if (b < 0) return a;
    if (b >= 127) return (a < 0) ? -1 : 0;
    uint32_t s = static_cast<uint32_t>(b);
    if (a >= 0) return static_cast<__int128>(static_cast<unsigned __int128>(a) >> s);
    unsigned __int128 mag = static_cast<unsigned __int128>(-(a + 1)) + 1u;
    unsigned __int128 shifted = (mag - 1u) >> s;
    return -static_cast<__int128>(shifted) - 1;
}

inline ExecStatus eval_alu2(AluOp op, __int128 a, __int128 b, __int128& out) noexcept {
    __int128 q = 0, r = 0;
    switch (op) {
        case AluOp::Add: return checked_add(a, b, out) ? ExecStatus::Ok : ExecStatus::TrapOverflow;
        case AluOp::Sub: return checked_sub(a, b, out) ? ExecStatus::Ok : ExecStatus::TrapOverflow;
        case AluOp::Mul: return checked_mul(a, b, out) ? ExecStatus::Ok : ExecStatus::TrapOverflow;
        case AluOp::Div:
            if (!checked_ediv_emod(a, b, q, r)) return ExecStatus::TrapOverflow;
            out = q; return ExecStatus::Ok;
        case AluOp::Mod:
            if (!checked_ediv_emod(a, b, q, r)) return ExecStatus::TrapOverflow;
            out = r; return ExecStatus::Ok;
        case AluOp::BitAnd:
            out = static_cast<__int128>(static_cast<unsigned __int128>(a) & static_cast<unsigned __int128>(b));
            return ExecStatus::Ok;
        case AluOp::BitXor:
            out = static_cast<__int128>(static_cast<unsigned __int128>(a) ^ static_cast<unsigned __int128>(b));
            return ExecStatus::Ok;
        case AluOp::Shr:
            out = total_shr(a, b); return ExecStatus::Ok;
        case AluOp::Lt: out = (a < b) ? 1 : 0; return ExecStatus::Ok;
        case AluOp::Le: out = (a <= b) ? 1 : 0; return ExecStatus::Ok;
        case AluOp::Eq: out = (a == b) ? 1 : 0; return ExecStatus::Ok;
        case AluOp::Ne: out = (a != b) ? 1 : 0; return ExecStatus::Ok;
    }
    return ExecStatus::TrapInvalid;
}

struct EvalResult {
    ExecStatus status{ExecStatus::Ok};
    Value      val{};
    uint64_t   vm_ticks{0};
    int64_t    scalar_i64() const noexcept { return static_cast<int64_t>(val.lanes[0]); }
};

struct VmEnv {
    std::array<Value, 16> slots{};
    const int64_t* arr{nullptr};
    int32_t n{0};
    const std::vector<OrganPayload>* organs{nullptr};
    uint64_t tick_budget{50000000ULL};
    uint64_t ticks{0};
    bool check_variant{true};
    int32_t call_depth{0};
};

inline ExecStatus eval_ast_node(
    const AstProgram& prog, int32_t node_idx, VmEnv& env, Value& out) noexcept {
    if (node_idx < 0 || static_cast<size_t>(node_idx) >= prog.nodes.size()) {
        return ExecStatus::TrapInvalid;
    }
    if (++env.ticks > env.tick_budget) return ExecStatus::TrapFuel;
    const AstNode& nd = prog.nodes[static_cast<size_t>(node_idx)];

    switch (nd.op) {
        case AstOp::Lit:
            out = Value::scalar(static_cast<__int128>(nd.lit_val));
            return ExecStatus::Ok;
        case AstOp::Var:
            if (nd.aux >= 16) return ExecStatus::TrapInvalid;
            out = env.slots[nd.aux];
            return ExecStatus::Ok;
        case AstOp::ArrLoad: {
            Value iv;
            ExecStatus st = eval_ast_node(prog, nd.ch[0], env, iv);
            if (st != ExecStatus::Ok) return st;
            const __int128 idx = iv.lanes[0];
            if (env.arr && idx >= 0 && idx < static_cast<__int128>(env.n)) {
                out = Value::scalar(static_cast<__int128>(env.arr[static_cast<size_t>(idx)]));
            } else {
                out = Value::scalar(0);
            }
            return ExecStatus::Ok;
        }
        case AstOp::Alu2: {
            Value va, vb;
            ExecStatus st = eval_ast_node(prog, nd.ch[0], env, va);
            if (st != ExecStatus::Ok) return st;
            st = eval_ast_node(prog, nd.ch[1], env, vb);
            if (st != ExecStatus::Ok) return st;
            __int128 res = 0;
            st = eval_alu2(static_cast<AluOp>(nd.aux), va.lanes[0], vb.lanes[0], res);
            if (st != ExecStatus::Ok) return st;
            out = Value::scalar(res);
            return ExecStatus::Ok;
        }
        case AstOp::Tuple: {
            uint8_t k = std::clamp<uint8_t>(nd.aux, 2, 4);
            Value tv;
            tv.arity = k;
            for (uint8_t i = 0; i < k; ++i) {
                Value ev;
                ExecStatus st = eval_ast_node(prog, nd.ch[i], env, ev);
                if (st != ExecStatus::Ok) return st;
                tv.lanes[i] = ev.lanes[0];
            }
            out = tv;
            return ExecStatus::Ok;
        }
        case AstOp::Proj: {
            Value tv;
            ExecStatus st = eval_ast_node(prog, nd.ch[0], env, tv);
            if (st != ExecStatus::Ok) return st;
            uint8_t comp = std::min<uint8_t>(nd.aux, 3);
            out = Value::scalar(comp < tv.arity ? tv.lanes[comp] : 0);
            return ExecStatus::Ok;
        }
        case AstOp::Let: {
            if (nd.aux >= 16) return ExecStatus::TrapInvalid;
            Value vv;
            ExecStatus st = eval_ast_node(prog, nd.ch[0], env, vv);
            if (st != ExecStatus::Ok) return st;
            Value saved = env.slots[nd.aux];
            env.slots[nd.aux] = vv;
            st = eval_ast_node(prog, nd.ch[1], env, out);
            env.slots[nd.aux] = saved;
            return st;
        }
        case AstOp::Select: {
            Value cv;
            ExecStatus st = eval_ast_node(prog, nd.ch[0], env, cv);
            if (st != ExecStatus::Ok) return st;
            return eval_ast_node(prog, (cv.lanes[0] != 0) ? nd.ch[1] : nd.ch[2], env, out);
        }
        case AstOp::ForRange: {
            if (nd.aux >= 15) return ExecStatus::TrapInvalid;
            Value vlo, vhi, vstate;
            ExecStatus st = eval_ast_node(prog, nd.ch[0], env, vlo);
            if (st != ExecStatus::Ok) return st;
            st = eval_ast_node(prog, nd.ch[1], env, vhi);
            if (st != ExecStatus::Ok) return st;
            st = eval_ast_node(prog, nd.ch[2], env, vstate);
            if (st != ExecStatus::Ok) return st;

            Value saved_i = env.slots[nd.aux];
            Value saved_s = env.slots[nd.aux + 1];
            const __int128 lo = vlo.lanes[0];
            const __int128 hi = vhi.lanes[0];
            if (lo <= hi) {
                for (__int128 i = lo; i <= hi; ++i) {
                    if (++env.ticks > env.tick_budget) {
                        env.slots[nd.aux] = saved_i;
                        env.slots[nd.aux + 1] = saved_s;
                        return ExecStatus::TrapFuel;
                    }
                    env.slots[nd.aux] = Value::scalar(i);
                    env.slots[nd.aux + 1] = vstate;
                    st = eval_ast_node(prog, nd.ch[3], env, vstate);
                    if (st != ExecStatus::Ok) {
                        env.slots[nd.aux] = saved_i;
                        env.slots[nd.aux + 1] = saved_s;
                        return st;
                    }
                }
            }
            env.slots[nd.aux] = saved_i;
            env.slots[nd.aux + 1] = saved_s;
            out = vstate;
            return ExecStatus::Ok;
        }
        case AstOp::WhileLoop: {
            if (nd.aux >= 16) return ExecStatus::TrapInvalid;
            Value vstate;
            ExecStatus st = eval_ast_node(prog, nd.ch[1], env, vstate);
            if (st != ExecStatus::Ok) return st;

            Value saved_s = env.slots[nd.aux];
            while (true) {
                if (++env.ticks > env.tick_budget) {
                    env.slots[nd.aux] = saved_s;
                    return ExecStatus::TrapFuel;
                }
                env.slots[nd.aux] = vstate;
                Value vcond;
                st = eval_ast_node(prog, nd.ch[0], env, vcond);
                if (st != ExecStatus::Ok) {
                    env.slots[nd.aux] = saved_s;
                    return st;
                }
                if (vcond.lanes[0] == 0) break;

                Value var_before;
                if (env.check_variant && nd.ch[3] >= 0) {
                    st = eval_ast_node(prog, nd.ch[3], env, var_before);
                    if (st != ExecStatus::Ok) {
                        env.slots[nd.aux] = saved_s;
                        return st;
                    }
                    if (var_before.lanes[0] < 0) {
                        env.slots[nd.aux] = saved_s;
                        return ExecStatus::TrapVariant;
                    }
                }

                Value vnext;
                st = eval_ast_node(prog, nd.ch[2], env, vnext);
                if (st != ExecStatus::Ok) {
                    env.slots[nd.aux] = saved_s;
                    return st;
                }

                if (env.check_variant && nd.ch[3] >= 0) {
                    env.slots[nd.aux] = vnext;
                    Value var_after;
                    st = eval_ast_node(prog, nd.ch[3], env, var_after);
                    if (st != ExecStatus::Ok) {
                        env.slots[nd.aux] = saved_s;
                        return st;
                    }
                    if (!(var_after.lanes[0] < var_before.lanes[0])) {
                        env.slots[nd.aux] = saved_s;
                        return ExecStatus::TrapVariant;
                    }
                }
                vstate = vnext;
            }
            env.slots[nd.aux] = saved_s;
            out = vstate;
            return ExecStatus::Ok;
        }
        case AstOp::CallOrgan: {
            if (!env.organs || nd.organ_id < 0 || env.call_depth > 24) {
                return ExecStatus::TrapInvalid;
            }
            const OrganPayload* cal = nullptr;
            for (const auto& cand_org : *env.organs) {
                if (cand_org.id == static_cast<uint32_t>(nd.organ_id)) {
                    cal = &cand_org;
                    break;
                }
            }
            if (!cal) return ExecStatus::TrapInvalid;
            uint8_t argc = std::min<uint8_t>(nd.aux, 4);
            std::array<Value, 4> args{};
            for (uint8_t i = 0; i < argc; ++i) {
                ExecStatus st = eval_ast_node(prog, nd.ch[i], env, args[i]);
                if (st != ExecStatus::Ok) return st;
            }
            std::array<Value, 16> saved_slots = env.slots;
            env.slots.fill(Value::scalar(0));
            for (uint8_t i = 0; i < argc; ++i) env.slots[i] = args[i];
            env.slots[15] = Value::scalar(static_cast<__int128>(env.n));
            ++env.call_depth;
            ExecStatus st = eval_ast_node(cal->ast, cal->ast.root, env, out);
            --env.call_depth;
            env.slots = saved_slots;
            return st;
        }
    }
    return ExecStatus::TrapInvalid;
}

inline EvalResult evaluate_program(
    const AstProgram& prog,
    const int64_t* params,
    uint8_t num_params,
    const int64_t* arr,
    int32_t n,
    const std::vector<OrganPayload>* organs = nullptr,
    uint64_t tick_budget = 50000000ULL,
    bool check_variant = true) noexcept {
    VmEnv env;
    env.arr = arr;
    env.n = n;
    env.organs = organs;
    env.tick_budget = tick_budget;
    env.check_variant = check_variant;
    for (uint8_t i = 0; i < std::min<uint8_t>(num_params, 8); ++i) {
        env.slots[i] = Value::scalar(params ? static_cast<__int128>(params[i]) : 0);
    }
    env.slots[15] = Value::scalar(static_cast<__int128>(n));

    EvalResult res;
    res.status = eval_ast_node(prog, prog.root, env, res.val);
    res.vm_ticks = env.ticks;
    if (res.status == ExecStatus::Ok && prog.return_arity == 1) {
        if (res.val.lanes[0] < kSafeI64Min || res.val.lanes[0] > kSafeI64Max) {
            res.status = ExecStatus::TrapOverflow;
        }
    }
    return res;
}

inline const char* ast_op_name(AstOp op) noexcept {
    switch (op) {
        case AstOp::Lit: return "Lit";
        case AstOp::Var: return "Var";
        case AstOp::ArrLoad: return "ArrLoad";
        case AstOp::Alu2: return "Alu2";
        case AstOp::Tuple: return "Tuple";
        case AstOp::Proj: return "Proj";
        case AstOp::Let: return "Let";
        case AstOp::Select: return "Select";
        case AstOp::ForRange: return "ForRange";
        case AstOp::WhileLoop: return "WhileLoop";
        case AstOp::CallOrgan: return "CallOrgan";
    }
    return "Unknown";
}

inline const char* alu_op_name(AluOp op) noexcept {
    switch (op) {
        case AluOp::Add: return "+";
        case AluOp::Sub: return "-";
        case AluOp::Mul: return "*";
        case AluOp::Div: return "/";
        case AluOp::Mod: return "%";
        case AluOp::BitAnd: return "&";
        case AluOp::BitXor: return "^";
        case AluOp::Shr: return ">>";
        case AluOp::Lt: return "<";
        case AluOp::Le: return "<=";
        case AluOp::Eq: return "==";
        case AluOp::Ne: return "!=";
    }
    return "?";
}

inline const char* lifecycle_name(LifecycleState s) noexcept {
    switch (s) {
        case LifecycleState::Active: return "Active";
        case LifecycleState::Superseded: return "Superseded";
        case LifecycleState::KnockedOut: return "KnockedOut";
        case LifecycleState::CandidateQuarantined: return "CandidateQuarantined";
    }
    return "Unknown";
}

inline std::string format_ast_expr(const AstProgram& prog, int32_t idx, int depth = 0) {
    if (idx < 0 || static_cast<size_t>(idx) >= prog.nodes.size() || depth > 48) return "_";
    const AstNode& nd = prog.nodes[static_cast<size_t>(idx)];
    std::ostringstream os;
    switch (nd.op) {
        case AstOp::Lit: os << nd.lit_val; break;
        case AstOp::Var:
            if (nd.aux >= kPatternHoleBase) os << "?H" << static_cast<int>(nd.aux - kPatternHoleBase);
            else os << "v" << static_cast<int>(nd.aux);
            break;
        case AstOp::ArrLoad: os << "A[" << format_ast_expr(prog, nd.ch[0], depth + 1) << "]"; break;
        case AstOp::Alu2:
            os << "(" << format_ast_expr(prog, nd.ch[0], depth + 1) << " "
               << alu_op_name(static_cast<AluOp>(nd.aux)) << " "
               << format_ast_expr(prog, nd.ch[1], depth + 1) << ")";
            break;
        case AstOp::Tuple: {
            uint8_t k = std::clamp<uint8_t>(nd.aux, 2, 4);
            os << "Tuple(";
            for (uint8_t i = 0; i < k; ++i) {
                if (i) os << ", ";
                os << format_ast_expr(prog, nd.ch[i], depth + 1);
            }
            os << ")";
            break;
        }
        case AstOp::Proj:
            os << "Proj" << static_cast<int>(nd.aux) << "(" << format_ast_expr(prog, nd.ch[0], depth + 1) << ")";
            break;
        case AstOp::Let:
            os << "(let v" << static_cast<int>(nd.aux) << "="
               << format_ast_expr(prog, nd.ch[0], depth + 1) << " in "
               << format_ast_expr(prog, nd.ch[1], depth + 1) << ")";
            break;
        case AstOp::Select:
            os << "(" << format_ast_expr(prog, nd.ch[0], depth + 1) << " ? "
               << format_ast_expr(prog, nd.ch[1], depth + 1) << " : "
               << format_ast_expr(prog, nd.ch[2], depth + 1) << ")";
            break;
        case AstOp::ForRange:
            os << "For(v" << static_cast<int>(nd.aux) << "="
               << format_ast_expr(prog, nd.ch[0], depth + 1) << ".."
               << format_ast_expr(prog, nd.ch[1], depth + 1) << ", v"
               << static_cast<int>(nd.aux + 1) << "="
               << format_ast_expr(prog, nd.ch[2], depth + 1) << " => "
               << format_ast_expr(prog, nd.ch[3], depth + 1) << ")";
            break;
        case AstOp::WhileLoop:
            os << "While(v" << static_cast<int>(nd.aux) << "="
               << format_ast_expr(prog, nd.ch[1], depth + 1) << "; cond="
               << format_ast_expr(prog, nd.ch[0], depth + 1) << "; step="
               << format_ast_expr(prog, nd.ch[2], depth + 1) << "; rank="
               << format_ast_expr(prog, nd.ch[3], depth + 1) << ")";
            break;
        case AstOp::CallOrgan: {
            os << "CallOrgan#" << nd.organ_id << "(";
            uint8_t k = std::min<uint8_t>(nd.aux, 4);
            for (uint8_t i = 0; i < k; ++i) {
                if (i) os << ", ";
                os << format_ast_expr(prog, nd.ch[i], depth + 1);
            }
            os << ")";
            break;
        }
    }
    return os.str();
}

inline void emit_cpp_runtime_preamble(std::ostringstream& os) {
    os << R"(#include <cstddef>
#include <cstdint>
#include <limits>
#include <array>

namespace {
struct RTVal {
    uint8_t arity{1};
    std::array<__int128, 4> lanes{};
    static RTVal scalar(__int128 x) { RTVal v; v.arity = 1; v.lanes[0] = x; return v; }
    static RTVal make_tuple(uint8_t k, __int128 a, __int128 b, __int128 c, __int128 d) {
        RTVal v; v.arity = k; v.lanes = {a, b, c, d}; return v;
    }
};
struct ExecCtx {
    uint64_t ticks{0};
    uint64_t tick_budget{50000000ULL};
    int32_t  status{0}; // 0=Ok, 1=TrapOverflow, 2=TrapFuel, 3=TrapVariant, 4=TrapInvalid
    int32_t  call_depth{0};
};
constexpr __int128 kI128Max = static_cast<__int128>((~static_cast<unsigned __int128>(0)) >> 1);
constexpr __int128 kI128Min = -kI128Max - 1;
constexpr int64_t kSafeI64Min = -std::numeric_limits<int64_t>::max();
constexpr int64_t kSafeI64Max = std::numeric_limits<int64_t>::max();
inline bool rt_add(__int128 a, __int128 b, __int128& out) {
    if ((b > 0 && a > kI128Max - b) || (b < 0 && a < kI128Min - b)) return false;
    out = a + b; return true;
}
inline bool rt_sub(__int128 a, __int128 b, __int128& out) {
    if ((b < 0 && a > kI128Max + b) || (b > 0 && a < kI128Min + b)) return false;
    out = a - b; return true;
}
inline bool rt_mul(__int128 a, __int128 b, __int128& out) {
    if (a == 0 || b == 0) { out = 0; return true; }
    if ((a == -1 && b == kI128Min) || (b == -1 && a == kI128Min)) return false;
    bool neg = (a < 0) ^ (b < 0);
    unsigned __int128 ua = (a < 0) ? (static_cast<unsigned __int128>(-(a + 1)) + 1u) : static_cast<unsigned __int128>(a);
    unsigned __int128 ub = (b < 0) ? (static_cast<unsigned __int128>(-(b + 1)) + 1u) : static_cast<unsigned __int128>(b);
    unsigned __int128 lim = neg ? (static_cast<unsigned __int128>(kI128Max) + 1u) : static_cast<unsigned __int128>(kI128Max);
    if (ua > lim / ub) return false;
    unsigned __int128 p = ua * ub;
    out = neg ? ((p == static_cast<unsigned __int128>(kI128Max) + 1u) ? kI128Min : -static_cast<__int128>(p))
              : static_cast<__int128>(p);
    return true;
}
inline __int128 rt_ediv(__int128 a, __int128 b, ExecCtx& ctx) {
    if (b == 0) return 0;
    if (a == kI128Min && b == -1) { ctx.status = 1; return 0; }
    __int128 q = a / b, r = a % b;
    if (r < 0) q += (b > 0) ? -1 : 1;
    return q;
}
inline __int128 rt_emod(__int128 a, __int128 b, ExecCtx& ctx) {
    if (b == 0) return 0;
    if (a == kI128Min && b == -1) { ctx.status = 1; return 0; }
    __int128 r = a % b;
    if (r < 0) r += (b > 0) ? b : -b;
    return r;
}
inline __int128 rt_shr(__int128 a, __int128 b) {
    if (b < 0) return a;
    if (b >= 127) return (a < 0) ? -1 : 0;
    uint32_t s = static_cast<uint32_t>(b);
    if (a >= 0) return static_cast<__int128>(static_cast<unsigned __int128>(a) >> s);
    unsigned __int128 mag = static_cast<unsigned __int128>(-(a + 1)) + 1u;
    return -static_cast<__int128>((mag - 1u) >> s) - 1;
}
} // namespace
static RTVal dispatch_organ_by_id(int32_t oid, const RTVal* args, uint8_t argc, const int64_t* arr, int32_t n, ExecCtx& ctx);
)";
}

inline std::string emit_cpp_node(
    const AstProgram& prog, int32_t idx, int& tmp_counter,
    const std::string& indent, std::ostringstream& stmts) {
    if (idx < 0 || static_cast<size_t>(idx) >= prog.nodes.size()) {
        stmts << indent << "ctx.status = 4; return RTVal::scalar(0);\n";
        return "RTVal::scalar(0)";
    }
    const AstNode& nd = prog.nodes[static_cast<size_t>(idx)];
    auto fresh = [&]() { return std::string("t") + std::to_string(tmp_counter++); };
    stmts << indent << "if (++ctx.ticks > ctx.tick_budget) { ctx.status = 2; return RTVal::scalar(0); }\n";

    switch (nd.op) {
        case AstOp::Lit: {
            std::string v = fresh();
            stmts << indent << "RTVal " << v << " = RTVal::scalar(static_cast<__int128>(" << nd.lit_val << "LL));\n";
            return v;
        }
        case AstOp::Var: {
            if (nd.aux >= 16) {
                stmts << indent << "ctx.status = 4; return RTVal::scalar(0);\n";
                return "RTVal::scalar(0)";
            }
            std::string v = fresh();
            stmts << indent << "RTVal " << v << " = s[" << static_cast<int>(nd.aux) << "];\n";
            return v;
        }
        case AstOp::ArrLoad: {
            std::string iv = emit_cpp_node(prog, nd.ch[0], tmp_counter, indent, stmts);
            std::string v = fresh();
            stmts << indent << "__int128 " << v << "_idx = " << iv << ".lanes[0];\n";
            stmts << indent << "RTVal " << v << " = RTVal::scalar((arr && " << v << "_idx >= 0 && "
                  << v << "_idx < n) ? static_cast<__int128>(arr[static_cast<size_t>(" << v << "_idx)]) : 0);\n";
            return v;
        }
        case AstOp::Alu2: {
            std::string va = emit_cpp_node(prog, nd.ch[0], tmp_counter, indent, stmts);
            std::string vb = emit_cpp_node(prog, nd.ch[1], tmp_counter, indent, stmts);
            std::string v = fresh();
            stmts << indent << "__int128 " << v << "_x = 0;\n";
            switch (static_cast<AluOp>(nd.aux)) {
                case AluOp::Add: stmts << indent << "if (!rt_add(" << va << ".lanes[0], " << vb << ".lanes[0], " << v << "_x)) { ctx.status = 1; return RTVal::scalar(0); }\n"; break;
                case AluOp::Sub: stmts << indent << "if (!rt_sub(" << va << ".lanes[0], " << vb << ".lanes[0], " << v << "_x)) { ctx.status = 1; return RTVal::scalar(0); }\n"; break;
                case AluOp::Mul: stmts << indent << "if (!rt_mul(" << va << ".lanes[0], " << vb << ".lanes[0], " << v << "_x)) { ctx.status = 1; return RTVal::scalar(0); }\n"; break;
                case AluOp::Div: stmts << indent << v << "_x = rt_ediv(" << va << ".lanes[0], " << vb << ".lanes[0], ctx); if (ctx.status != 0) return RTVal::scalar(0);\n"; break;
                case AluOp::Mod: stmts << indent << v << "_x = rt_emod(" << va << ".lanes[0], " << vb << ".lanes[0], ctx); if (ctx.status != 0) return RTVal::scalar(0);\n"; break;
                case AluOp::BitAnd: stmts << indent << v << "_x = static_cast<__int128>(static_cast<unsigned __int128>(" << va << ".lanes[0]) & static_cast<unsigned __int128>(" << vb << ".lanes[0]));\n"; break;
                case AluOp::BitXor: stmts << indent << v << "_x = static_cast<__int128>(static_cast<unsigned __int128>(" << va << ".lanes[0]) ^ static_cast<unsigned __int128>(" << vb << ".lanes[0]));\n"; break;
                case AluOp::Shr: stmts << indent << v << "_x = rt_shr(" << va << ".lanes[0], " << vb << ".lanes[0]);\n"; break;
                case AluOp::Lt: stmts << indent << v << "_x = (" << va << ".lanes[0] < " << vb << ".lanes[0]) ? 1 : 0;\n"; break;
                case AluOp::Le: stmts << indent << v << "_x = (" << va << ".lanes[0] <= " << vb << ".lanes[0]) ? 1 : 0;\n"; break;
                case AluOp::Eq: stmts << indent << v << "_x = (" << va << ".lanes[0] == " << vb << ".lanes[0]) ? 1 : 0;\n"; break;
                case AluOp::Ne: stmts << indent << v << "_x = (" << va << ".lanes[0] != " << vb << ".lanes[0]) ? 1 : 0;\n"; break;
                default: stmts << indent << "ctx.status = 4; return RTVal::scalar(0);\n"; break;
            }
            stmts << indent << "RTVal " << v << " = RTVal::scalar(" << v << "_x);\n";
            return v;
        }
        case AstOp::Tuple: {
            uint8_t k = std::clamp<uint8_t>(nd.aux, 2, 4);
            std::string cs[4]{"RTVal::scalar(0)", "RTVal::scalar(0)", "RTVal::scalar(0)", "RTVal::scalar(0)"};
            for (uint8_t i = 0; i < k; ++i) cs[i] = emit_cpp_node(prog, nd.ch[i], tmp_counter, indent, stmts);
            std::string v = fresh();
            stmts << indent << "RTVal " << v << " = RTVal::make_tuple(" << static_cast<int>(k) << ", "
                  << cs[0] << ".lanes[0], " << cs[1] << ".lanes[0], "
                  << cs[2] << ".lanes[0], " << cs[3] << ".lanes[0]);\n";
            return v;
        }
        case AstOp::Proj: {
            std::string tv = emit_cpp_node(prog, nd.ch[0], tmp_counter, indent, stmts);
            std::string v = fresh();
            uint8_t comp = std::min<uint8_t>(nd.aux, 3);
            stmts << indent << "RTVal " << v << " = RTVal::scalar((" << static_cast<int>(comp) << " < " << tv << ".arity) ? "
                  << tv << ".lanes[" << static_cast<int>(comp) << "] : 0);\n";
            return v;
        }
        case AstOp::Let: {
            if (nd.aux >= 16) {
                stmts << indent << "ctx.status = 4; return RTVal::scalar(0);\n";
                return "RTVal::scalar(0)";
            }
            std::string vv = emit_cpp_node(prog, nd.ch[0], tmp_counter, indent, stmts);
            std::string sv = fresh() + "_save";
            uint8_t slot = nd.aux;
            stmts << indent << "RTVal " << sv << " = s[" << static_cast<int>(slot) << "]; s[" << static_cast<int>(slot) << "] = " << vv << ";\n";
            std::string bv = emit_cpp_node(prog, nd.ch[1], tmp_counter, indent, stmts);
            stmts << indent << "s[" << static_cast<int>(slot) << "] = " << sv << ";\n";
            return bv;
        }
        case AstOp::Select: {
            std::string cv = emit_cpp_node(prog, nd.ch[0], tmp_counter, indent, stmts);
            std::string v = fresh();
            stmts << indent << "RTVal " << v << ";\n";
            stmts << indent << "if (" << cv << ".lanes[0] != 0) {\n";
            std::string tv = emit_cpp_node(prog, nd.ch[1], tmp_counter, indent + "  ", stmts);
            stmts << indent << "  " << v << " = " << tv << ";\n";
            stmts << indent << "} else {\n";
            std::string fv = emit_cpp_node(prog, nd.ch[2], tmp_counter, indent + "  ", stmts);
            stmts << indent << "  " << v << " = " << fv << ";\n";
            stmts << indent << "}\n";
            return v;
        }
        case AstOp::ForRange: {
            if (nd.aux >= 15) {
                stmts << indent << "ctx.status = 4; return RTVal::scalar(0);\n";
                return "RTVal::scalar(0)";
            }
            std::string vlo = emit_cpp_node(prog, nd.ch[0], tmp_counter, indent, stmts);
            std::string vhi = emit_cpp_node(prog, nd.ch[1], tmp_counter, indent, stmts);
            std::string vinit = emit_cpp_node(prog, nd.ch[2], tmp_counter, indent, stmts);
            uint8_t si = nd.aux;
            uint8_t ss = si + 1;
            std::string v = fresh();
            stmts << indent << "RTVal " << v << " = " << vinit << ";\n";
            stmts << indent << "RTVal " << v << "_si = s[" << static_cast<int>(si) << "], " << v << "_ss = s[" << static_cast<int>(ss) << "];\n";
            stmts << indent << "for (__int128 " << v << "_i = " << vlo << ".lanes[0]; " << v << "_i <= " << vhi << ".lanes[0]; ++" << v << "_i) {\n";
            stmts << indent << "  if (++ctx.ticks > ctx.tick_budget) { ctx.status = 2; s[" << static_cast<int>(si) << "] = " << v << "_si; s[" << static_cast<int>(ss) << "] = " << v << "_ss; return RTVal::scalar(0); }\n";
            stmts << indent << "  s[" << static_cast<int>(si) << "] = RTVal::scalar(" << v << "_i);\n";
            stmts << indent << "  s[" << static_cast<int>(ss) << "] = " << v << ";\n";
            std::string bv = emit_cpp_node(prog, nd.ch[3], tmp_counter, indent + "  ", stmts);
            stmts << indent << "  " << v << " = " << bv << ";\n";
            stmts << indent << "}\n";
            stmts << indent << "s[" << static_cast<int>(si) << "] = " << v << "_si; s[" << static_cast<int>(ss) << "] = " << v << "_ss;\n";
            return v;
        }
        case AstOp::WhileLoop: {
            if (nd.aux >= 16) {
                stmts << indent << "ctx.status = 4; return RTVal::scalar(0);\n";
                return "RTVal::scalar(0)";
            }
            std::string vinit = emit_cpp_node(prog, nd.ch[1], tmp_counter, indent, stmts);
            uint8_t ss = nd.aux;
            std::string v = fresh();
            stmts << indent << "RTVal " << v << " = " << vinit << ";\n";
            stmts << indent << "RTVal " << v << "_ss = s[" << static_cast<int>(ss) << "];\n";
            stmts << indent << "while (true) {\n";
            stmts << indent << "  if (++ctx.ticks > ctx.tick_budget) { ctx.status = 2; s[" << static_cast<int>(ss) << "] = " << v << "_ss; return RTVal::scalar(0); }\n";
            stmts << indent << "  s[" << static_cast<int>(ss) << "] = " << v << ";\n";
            std::string cv = emit_cpp_node(prog, nd.ch[0], tmp_counter, indent + "  ", stmts);
            stmts << indent << "  if (" << cv << ".lanes[0] == 0) break;\n";
            if (nd.ch[3] >= 0) {
                std::string vb = emit_cpp_node(prog, nd.ch[3], tmp_counter, indent + "  ", stmts);
                stmts << indent << "  if (" << vb << ".lanes[0] < 0) { ctx.status = 3; s[" << static_cast<int>(ss) << "] = " << v << "_ss; return RTVal::scalar(0); }\n";
                std::string nv = emit_cpp_node(prog, nd.ch[2], tmp_counter, indent + "  ", stmts);
                stmts << indent << "  s[" << static_cast<int>(ss) << "] = " << nv << ";\n";
                std::string va = emit_cpp_node(prog, nd.ch[3], tmp_counter, indent + "  ", stmts);
                stmts << indent << "  if (!(" << va << ".lanes[0] < " << vb << ".lanes[0])) { ctx.status = 3; s[" << static_cast<int>(ss) << "] = " << v << "_ss; return RTVal::scalar(0); }\n";
                stmts << indent << "  " << v << " = " << nv << ";\n";
            } else {
                std::string nv = emit_cpp_node(prog, nd.ch[2], tmp_counter, indent + "  ", stmts);
                stmts << indent << "  " << v << " = " << nv << ";\n";
            }
            stmts << indent << "}\n";
            stmts << indent << "s[" << static_cast<int>(ss) << "] = " << v << "_ss;\n";
            return v;
        }
        case AstOp::CallOrgan: {
            if (nd.organ_id < 0) {
                stmts << indent << "ctx.status = 4; return RTVal::scalar(0);\n";
                return "RTVal::scalar(0)";
            }
            uint8_t argc = std::min<uint8_t>(nd.aux, 4);
            std::string v = fresh();
            stmts << indent << "RTVal " << v << "_args[4]{RTVal::scalar(0), RTVal::scalar(0), RTVal::scalar(0), RTVal::scalar(0)};\n";
            for (uint8_t i = 0; i < argc; ++i) {
                std::string ai = emit_cpp_node(prog, nd.ch[i], tmp_counter, indent, stmts);
                stmts << indent << v << "_args[" << static_cast<int>(i) << "] = " << ai << ";\n";
            }
            stmts << indent << "if (ctx.call_depth > 24) { ctx.status = 4; return RTVal::scalar(0); }\n";
            stmts << indent << "++ctx.call_depth;\n";
            stmts << indent << "RTVal " << v << " = dispatch_organ_by_id(" << nd.organ_id << ", " << v << "_args, "
                  << static_cast<int>(argc) << ", arr, n, ctx);\n";
            stmts << indent << "--ctx.call_depth;\n";
            stmts << indent << "if (ctx.status != 0) return RTVal::scalar(0);\n";
            return v;
        }
    }
    stmts << indent << "ctx.status = 4; return RTVal::scalar(0);\n";
    return "RTVal::scalar(0)";
}

inline std::string emit_cpp_organ_fn(const OrganPayload& org) {
    std::ostringstream fn;
    fn << "static RTVal organ_" << org.id << "(";
    for (uint8_t i = 0; i < org.ast.param_argc; ++i) {
        fn << "RTVal p" << static_cast<int>(i) << ", ";
    }
    fn << "const int64_t* arr, int32_t n, ExecCtx& ctx) {\n";
    fn << "  std::array<RTVal, 16> s{};\n";
    for (uint8_t i = 0; i < std::min<uint8_t>(org.ast.param_argc, 8); ++i) {
        fn << "  s[" << static_cast<int>(i) << "] = p" << static_cast<int>(i) << ";\n";
    }
    fn << "  s[15] = RTVal::scalar(static_cast<__int128>(n));\n";
    int tmp_counter = 0;
    std::ostringstream stmts;
    std::string ret = emit_cpp_node(org.ast, org.ast.root, tmp_counter, "  ", stmts);
    fn << stmts.str();
    fn << "  return " << ret << ";\n}\n";
    return fn.str();
}

} // namespace fn_exp

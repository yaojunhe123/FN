#pragma once

#include "unified_ast_vm.hpp"

#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace fn_shared {

struct FnNativeFullI128 {
    uint64_t lo{0u};
    int64_t  hi{0};
};

struct FnNativeFullVal {
    uint8_t carrier{0u};
    uint8_t arity{1u};
    uint8_t is_rat{0u};
    uint8_t is_iv{0u};
    uint64_t modulus{0u};
    FnNativeFullI128 lanes[4]{};
    FnNativeFullI128 rat_num[4]{};
    FnNativeFullI128 rat_den[4]{};
    FnNativeFullI128 iv_lo[4]{};
    FnNativeFullI128 iv_hi[4]{};
};

inline FnNativeFullI128 pack_i128_abi(__int128 x) noexcept {
    unsigned __int128 u = static_cast<unsigned __int128>(x);
    return {static_cast<uint64_t>(u), static_cast<int64_t>(u >> 64)};
}

inline __int128 unpack_i128_abi(FnNativeFullI128 p) noexcept {
    unsigned __int128 u = (static_cast<unsigned __int128>(static_cast<uint64_t>(p.hi)) << 64) |
                          static_cast<unsigned __int128>(p.lo);
    return static_cast<__int128>(u);
}

inline void validate_ast_for_codegen(
    const AstProgram& prog, int32_t nid,
    const std::vector<OrganPayload>* organs_opt = nullptr, int depth = 0) {
    if (depth > 256) throw std::runtime_error("CODEGEN_REJECTED: AST recursion depth > 256");
    if (nid < 0 || static_cast<size_t>(nid) >= prog.nodes.size()) {
        throw std::runtime_error("CODEGEN_REJECTED: invalid node index " + std::to_string(nid));
    }
    const AstNode& n = prog.nodes[static_cast<size_t>(nid)];
    if (is_memory_op(n.op) && prog.dsl_tier == DslTier::Core11) {
        throw std::runtime_error("CODEGEN_REJECTED: Memory15 node in Core11 AST");
    }
    if (n.carrier == CarrierTag::TypeVar) {
        throw std::runtime_error("CODEGEN_REJECTED: uninstantiated TypeVar carrier in native codegen");
    }
    if (n.carrier == CarrierTag::ModM) {
        uint64_t eff_m = (n.modulus != 0u) ? n.modulus : prog.default_modulus;
        if (eff_m == 0u) throw std::runtime_error("CODEGEN_REJECTED: ModM node with modulus == 0");
    }
    auto req = [&](int slot) {
        validate_ast_for_codegen(prog, n.ch[static_cast<size_t>(slot)], organs_opt, depth + 1);
    };
    switch (n.op) {
        case AstOp::Lit:
        case AstOp::Var:
            if (n.op == AstOp::Var && n.subop >= 16u) throw std::runtime_error("CODEGEN_REJECTED: Var slot >= 16");
            return;
        case AstOp::ArrLoad:
            req(0); return;
        case AstOp::Alu2:
            if (n.subop > static_cast<uint8_t>(AluOp::Ne)) {
                throw std::runtime_error("CODEGEN_REJECTED: unknown AluOp");
            }
            if (n.carrier == CarrierTag::IntervalQ64_64 || n.carrier == CarrierTag::ExactRat || n.carrier == CarrierTag::ModM) {
                auto aop = static_cast<AluOp>(n.subop);
                if (aop == AluOp::Mod || aop == AluOp::BitAnd || aop == AluOp::BitXor || aop == AluOp::Shr) {
                    throw std::runtime_error("CODEGEN_REJECTED: unsupported AluOp for non-Int128 carrier");
                }
            }
            req(0); req(1); return;
        case AstOp::Tuple:
            if (n.subop < 1u || n.subop > 4u) throw std::runtime_error("CODEGEN_REJECTED: Tuple arity out of 1..4");
            for (uint8_t k = 0; k < n.subop; ++k) req(k);
            return;
        case AstOp::Proj:
            if (n.subop >= 4u) throw std::runtime_error("CODEGEN_REJECTED: Proj index >= 4");
            req(0); return;
        case AstOp::Let:
            if (n.subop >= 16u) throw std::runtime_error("CODEGEN_REJECTED: Let slot >= 16");
            req(0); req(1); return;
        case AstOp::Select:
            req(0); req(1); req(2); return;
        case AstOp::ForRange:
            if (n.subop + 1u >= 16u) throw std::runtime_error("CODEGEN_REJECTED: ForRange slot >= 15");
            req(0); req(1); req(2); req(3); return;
        case AstOp::WhileLoop:
            if (n.subop >= 16u) throw std::runtime_error("CODEGEN_REJECTED: WhileLoop slot >= 16");
            req(0); req(1); req(2); req(3); return;
        case AstOp::CallOrgan: {
            if (!organs_opt) throw std::runtime_error("CODEGEN_REJECTED: CallOrgan without organ table");
            uint32_t tid = static_cast<uint32_t>(n.imm);
            const OrganPayload* found = nullptr;
            for (const auto& o : *organs_opt) if (o.id == tid) { found = &o; break; }
            if (!found) throw std::runtime_error("CODEGEN_REJECTED: missing CallOrgan target " + std::to_string(tid));
            for (uint8_t k = 0; k < found->ast.param_argc && k < 4u; ++k) {
                if (n.ch[k] >= 0) req(k);
            }
            return;
        }
        case AstOp::AllocBuf:
            req(0);
            if (n.ch[1] >= 0) req(1);
            return;
        case AstOp::BufLoad:
            req(0); req(1); return;
        case AstOp::Store:
            req(0); req(1); req(2); return;
        case AstOp::BufLen:
            req(0); return;
    }
    throw std::runtime_error("CODEGEN_REJECTED: invalid AstOp opcode " + std::to_string(static_cast<int>(n.op)));
}

inline std::string fmt_i64_literal(int64_t v) {
    if (v == std::numeric_limits<int64_t>::min()) return "(-9223372036854775807LL - 1LL)";
    return std::to_string(v) + "LL";
}

inline std::string emit_native_cpp_module(const SystemState& state) {
    struct EmitTarget {
        uint32_t dispatch_id{0u};
        const AstProgram* ast{nullptr};
    };
    std::vector<EmitTarget> targets;
    for (const auto& o : state.organs) {
        if (o.topo == TopoKind::PolySchema) continue;
        bool has_tv = (o.ast.default_carrier == CarrierTag::TypeVar);
        for (const auto& nd : o.ast.nodes) if (nd.carrier == CarrierTag::TypeVar) has_tv = true;
        if (has_tv) continue;
        validate_ast_for_codegen(o.ast, o.ast.root, &state.organs);
        targets.push_back({o.id, &o.ast});
    }
    struct RoutedTarget {
        uint32_t task_id{0u};
        uint32_t organ_id{0u};
        int64_t domain_lo{0};
        int64_t domain_hi{0};
        uint64_t max_ticks{0u};
    };
    std::vector<RoutedTarget> routed_targets;
    for (const auto& rt : state.routing_table) {
        if (rt.organ_id < 0) continue;
        const OrganPayload* org = nullptr;
        for (const auto& o : state.organs) {
            if (static_cast<int32_t>(o.id) == rt.organ_id) { org = &o; break; }
        }
        const StatusEntry* se = nullptr;
        for (const auto& s : state.status_index) {
            if (static_cast<int32_t>(s.organ_id) == rt.organ_id) { se = &s; break; }
        }
        if (!org || !se || se->active_flag == 0u || org->knowledge != KnowledgeStatus::Verified) continue;
        CanonicalCertBinding bind;
        for (const auto& c : state.certs) {
            if (c.organ_id == org->id && c.target_ast_sha256 == org->ast_sha256 &&
                c.evidence_level == EvidenceLevel::UniversalDomainProved &&
                c.semantic == CertGrade::LeanProved &&
                parse_canonical_cert_domain_guard(c.domain_guard, bind) &&
                bind.task_id == rt.task_id) {
                routed_targets.push_back({rt.task_id, org->id, bind.domain_lo, bind.domain_hi, bind.resource_tick_bound});
                break;
            }
        }
    }

    for (const auto& lo : state.learner_state.learner_organs) {
        if (lo.role == LearnerOrganRole::SubtermGeneratorMacro) continue;
        bool has_hole = (lo.ast.default_carrier == CarrierTag::TypeVar);
        for (const auto& nd : lo.ast.nodes) {
            if (nd.carrier == CarrierTag::TypeVar ||
                (nd.op == AstOp::Var && nd.subop >= kPatternHoleBase)) has_hole = true;
        }
        if (has_hole) continue;
        validate_ast_for_codegen(lo.ast, lo.ast.root, &state.organs);
        targets.push_back({100000u + lo.id, &lo.ast});
    }

    std::ostringstream os;
    os << "#include <algorithm>\n#include <array>\n#include <cstdint>\n#include <vector>\n\n"
       << "extern \"C\" {\n"
       << "struct FnNativeFullI128 { uint64_t lo; int64_t hi; };\n"
       << "struct FnNativeFullVal {\n"
       << "    uint8_t carrier; uint8_t arity; uint8_t is_rat; uint8_t is_iv; uint64_t modulus;\n"
       << "    FnNativeFullI128 lanes[4]; FnNativeFullI128 rat_num[4]; FnNativeFullI128 rat_den[4];\n"
       << "    FnNativeFullI128 iv_lo[4]; FnNativeFullI128 iv_hi[4];\n"
       << "};\n"
       << "int64_t fn_native_eval(uint32_t organ_id, int64_t x0, int64_t x1, int32_t* st_out);\n"
       << "void fn_native_eval_rat(uint32_t organ_id, int64_t n0, int64_t d0, int64_t n1, int64_t d1,\n"
       << "                        int64_t* num_out, int64_t* den_out, int32_t* st_out);\n"
       << "int32_t fn_native_eval_full(uint32_t organ_id, const FnNativeFullVal* args, uint32_t argc,\n"
       << "                            const int64_t* arr, uint32_t arr_len, FnNativeFullVal* out);\n"
       << "int32_t fn_eval_routed_task_full(uint32_t task_id, const FnNativeFullVal* args, uint32_t argc,\n"
       << "                                 const int64_t* arr, uint32_t arr_len, FnNativeFullVal* out);\n"
       << "uint64_t fn_native_last_ticks();\n"
       << "}\n\nnamespace {\n\n"
       << "constexpr __int128 kI128Min = static_cast<__int128>(static_cast<unsigned __int128>(1) << 127);\n"
       << "constexpr __int128 kI128Max = static_cast<__int128>((static_cast<unsigned __int128>(1) << 127) - 1u);\n\n"
       << "inline FnNativeFullI128 pack_i128(__int128 x) noexcept {\n"
       << "    unsigned __int128 u = static_cast<unsigned __int128>(x);\n"
       << "    return {static_cast<uint64_t>(u), static_cast<int64_t>(u >> 64)};\n"
       << "}\n"
       << "inline __int128 unpack_i128(FnNativeFullI128 p) noexcept {\n"
       << "    unsigned __int128 u = (static_cast<unsigned __int128>(static_cast<uint64_t>(p.hi)) << 64) | static_cast<unsigned __int128>(p.lo);\n"
       << "    return static_cast<__int128>(u);\n"
       << "}\n\n"
       << "struct NativeVal {\n"
       << "    uint8_t carrier{0u}; uint8_t arity{1u}; bool is_rat{false}; bool is_iv{false}; uint64_t modulus{0u};\n"
       << "    __int128 lanes[4]{}; __int128 rat_num[4]{}; __int128 rat_den[4]{1,1,1,1};\n"
       << "    __int128 iv_lo[4]{}; __int128 iv_hi[4]{};\n"
       << "};\n\n"
       << "static thread_local uint64_t g_last_native_ticks = 0u;\n\n"
       << "struct NativeCtx {\n"
       << "    int32_t status{0}; uint64_t ticks{0}; uint64_t fuel{50000000ULL}; uint32_t depth{0};\n"
       << "    std::array<NativeVal, 16> slots{};\n"
       << "    std::vector<std::vector<__int128>> bufs{};\n"
       << "};\n\n"
       << "inline bool tick_ok(NativeCtx& c) noexcept { if (++c.ticks > c.fuel) { c.status = 2; return false; } return true; }\n\n"
       << "inline __int128 ediv_i128(__int128 a, __int128 b, NativeCtx& c) noexcept {\n"
       << "    if (b == 0) return 0;\n"
       << "    if (a == kI128Min && b == -1) { c.status = 1; return 0; }\n"
       << "    __int128 q = a / b; __int128 r = a % b;\n"
       << "    if (r < 0) q += (b > 0) ? -1 : 1;\n"
       << "    return q;\n"
       << "}\n\n"
       << "inline __int128 emod_i128(__int128 a, __int128 b, NativeCtx& c) noexcept {\n"
       << "    if (b == 0) return 0;\n"
       << "    if (a == kI128Min && b == -1) { c.status = 1; return 0; }\n"
       << "    __int128 r = a % b;\n"
       << "    if (r < 0) r += (b < 0 ? -b : b);\n"
       << "    return r;\n"
       << "}\n\n"
       << "inline __int128 fshr_i128(__int128 a, __int128 sh) noexcept {\n"
       << "    if (sh <= 0) return a;\n"
       << "    if (sh >= 127) return (a < 0) ? -1 : 0;\n"
       << "    uint32_t s = static_cast<uint32_t>(sh);\n"
       << "    if (a >= 0) return a >> s;\n"
       << "    unsigned __int128 ua = static_cast<unsigned __int128>(-(a + 1)) + 1u;\n"
       << "    unsigned __int128 q = (ua + ((static_cast<unsigned __int128>(1) << s) - 1u)) >> s;\n"
       << "    return (q == 0) ? 0 : (-static_cast<__int128>(q - 1u) - 1);\n"
       << "}\n\n"
       << "inline __int128 norm_mod(__int128 x, uint64_t m) noexcept {\n"
       << "    __int128 mod = static_cast<__int128>(m);\n"
       << "    __int128 r = x % mod;\n"
       << "    if (r < 0) r += mod;\n"
       << "    return r;\n"
       << "}\n\n"
       << "inline bool mod_inv(__int128 a, uint64_t m, uint64_t& inv_out) noexcept {\n"
       << "    __int128 t = 0, newt = 1, r = static_cast<__int128>(m), newr = norm_mod(a, m);\n"
       << "    if (newr == 0) return false;\n"
       << "    while (newr != 0) {\n"
       << "        __int128 q = r / newr;\n"
       << "        __int128 nt = t - q * newt; t = newt; newt = nt;\n"
       << "        __int128 nr = r - q * newr; r = newr; newr = nr;\n"
       << "    }\n"
       << "    if (r != 1) return false;\n"
       << "    if (t < 0) t += static_cast<__int128>(m);\n"
       << "    inv_out = static_cast<uint64_t>(t);\n"
       << "    return true;\n"
       << "}\n\n"
       << "inline unsigned __int128 gcd_u128(unsigned __int128 a, unsigned __int128 b) noexcept {\n"
       << "    while (b != 0u) { unsigned __int128 t = a % b; a = b; b = t; }\n"
       << "    return a;\n"
       << "}\n\n"
       << "inline NativeVal make_rat_norm(__int128 num, __int128 den, NativeCtx& c) noexcept {\n"
       << "    if (den == 0) { c.status = 7; return {}; }\n"
       << "    if (num == 0) { NativeVal v{}; v.carrier = 2u; v.is_rat = true; v.rat_num[0] = 0; v.rat_den[0] = 1; return v; }\n"
       << "    if (den < 0) {\n"
       << "        if (num == kI128Min || den == kI128Min) { c.status = 1; return {}; }\n"
       << "        num = -num; den = -den;\n"
       << "    }\n"
       << "    unsigned __int128 un = (num < 0) ? (static_cast<unsigned __int128>(-(num + 1)) + 1u) : static_cast<unsigned __int128>(num);\n"
       << "    unsigned __int128 ud = static_cast<unsigned __int128>(den);\n"
       << "    unsigned __int128 g = gcd_u128(un, ud);\n"
       << "    if (g > 1u) { num /= static_cast<__int128>(g); den /= static_cast<__int128>(g); }\n"
       << "    NativeVal v{}; v.carrier = 2u; v.is_rat = true; v.rat_num[0] = num; v.rat_den[0] = den; v.lanes[0] = (num / den);\n"
       << "    return v;\n"
       << "}\n\n"
       << "inline NativeVal rat_alu(int subop, const NativeVal& a, const NativeVal& b, NativeCtx& c) noexcept {\n"
       << "    __int128 an = a.is_rat ? a.rat_num[0] : a.lanes[0], ad = a.is_rat ? a.rat_den[0] : 1;\n"
       << "    __int128 bn = b.is_rat ? b.rat_num[0] : b.lanes[0], bd = b.is_rat ? b.rat_den[0] : 1;\n"
       << "    if (ad == 0 || bd == 0) { c.status = 7; return {}; }\n"
       << "    if (subop == 0 || subop == 1) {\n"
       << "        __int128 p1 = 0, p2 = 0, den = 0, num = 0;\n"
       << "        __int128 sbn = (subop == 0) ? bn : -bn;\n"
       << "        if (__builtin_mul_overflow(an, bd, &p1) || __builtin_mul_overflow(sbn, ad, &p2) ||\n"
       << "            __builtin_mul_overflow(ad, bd, &den) || __builtin_add_overflow(p1, p2, &num)) { c.status = 1; return {}; }\n"
       << "        return make_rat_norm(num, den, c);\n"
       << "    } else if (subop == 2) {\n"
       << "        __int128 num = 0, den = 0;\n"
       << "        if (__builtin_mul_overflow(an, bn, &num) || __builtin_mul_overflow(ad, bd, &den)) { c.status = 1; return {}; }\n"
       << "        return make_rat_norm(num, den, c);\n"
       << "    } else if (subop == 3) {\n"
       << "        if (bn == 0) { c.status = 7; return {}; }\n"
       << "        __int128 num = 0, den = 0;\n"
       << "        if (__builtin_mul_overflow(an, bd, &num) || __builtin_mul_overflow(ad, bn, &den)) { c.status = 1; return {}; }\n"
       << "        return make_rat_norm(num, den, c);\n"
       << "    } else {\n"
       << "        __int128 lhs = 0, rhs = 0;\n"
       << "        if (__builtin_mul_overflow(an, bd, &lhs) || __builtin_mul_overflow(bn, ad, &rhs)) { c.status = 1; return {}; }\n"
       << "        NativeVal r{};\n"
       << "        if (subop == 8) r.lanes[0] = (lhs < rhs) ? 1 : 0;\n"
       << "        else if (subop == 9) r.lanes[0] = (lhs <= rhs) ? 1 : 0;\n"
       << "        else if (subop == 10) r.lanes[0] = (lhs == rhs) ? 1 : 0;\n"
       << "        else if (subop == 11) r.lanes[0] = (lhs != rhs) ? 1 : 0;\n"
       << "        else c.status = 4;\n"
       << "        return r;\n"
       << "    }\n"
       << "}\n\n"
       << "inline NativeVal iv_mul(__int128 al, __int128 ah, __int128 bl, __int128 bh, NativeCtx& c) noexcept {\n"
       << "    const __int128 ca[4]{al, al, ah, ah};\n"
       << "    const __int128 cb[4]{bl, bh, bl, bh};\n"
       << "    __int128 olo = kI128Max, ohi = kI128Min;\n"
       << "    for (int i = 0; i < 4; ++i) {\n"
       << "        __int128 a = ca[i], b = cb[i];\n"
       << "        if (a == 0 || b == 0) { if (0 < olo) olo = 0; if (0 > ohi) ohi = 0; continue; }\n"
       << "        bool neg = ((a < 0) != (b < 0));\n"
       << "        unsigned __int128 ua = (a < 0) ? (static_cast<unsigned __int128>(-(a + 1)) + 1u) : static_cast<unsigned __int128>(a);\n"
       << "        unsigned __int128 ub = (b < 0) ? (static_cast<unsigned __int128>(-(b + 1)) + 1u) : static_cast<unsigned __int128>(b);\n"
       << "        uint64_t a0 = static_cast<uint64_t>(ua), a1 = static_cast<uint64_t>(ua >> 64);\n"
       << "        uint64_t b0 = static_cast<uint64_t>(ub), b1 = static_cast<uint64_t>(ub >> 64);\n"
       << "        unsigned __int128 p00 = static_cast<unsigned __int128>(a0) * b0;\n"
       << "        unsigned __int128 p01 = static_cast<unsigned __int128>(a0) * b1;\n"
       << "        unsigned __int128 p10 = static_cast<unsigned __int128>(a1) * b0;\n"
       << "        unsigned __int128 p11 = static_cast<unsigned __int128>(a1) * b1;\n"
       << "        uint64_t l0 = static_cast<uint64_t>(p00);\n"
       << "        unsigned __int128 col1 = (p00 >> 64) + static_cast<uint64_t>(p01) + static_cast<uint64_t>(p10);\n"
       << "        uint64_t l1 = static_cast<uint64_t>(col1);\n"
       << "        unsigned __int128 col2 = (col1 >> 64) + (p01 >> 64) + (p10 >> 64) + static_cast<uint64_t>(p11);\n"
       << "        uint64_t l2 = static_cast<uint64_t>(col2);\n"
       << "        unsigned __int128 col3 = (col2 >> 64) + (p11 >> 64);\n"
       << "        if (static_cast<uint64_t>(col3) != 0) { c.status = 9; return {}; }\n"
       << "        unsigned __int128 mq = (static_cast<unsigned __int128>(l2) << 64) | l1;\n"
       << "        static constexpr unsigned __int128 kMP = (static_cast<unsigned __int128>(0x7FFFFFFFFFFFFFFFULL) << 64) | 0xFFFFFFFFFFFFFFFFULL;\n"
       << "        static constexpr unsigned __int128 kMN = static_cast<unsigned __int128>(1) << 127;\n"
       << "        __int128 fl = 0, cl = 0;\n"
       << "        if (!neg) {\n"
       << "            if (mq > kMP) { c.status = 9; return {}; }\n"
       << "            fl = static_cast<__int128>(mq);\n"
       << "            unsigned __int128 mqc = (l0 != 0) ? (mq + 1u) : mq;\n"
       << "            if ((l0 != 0 && mqc == 0) || mqc > kMP) { c.status = 9; return {}; }\n"
       << "            cl = static_cast<__int128>(mqc);\n"
       << "        } else {\n"
       << "            unsigned __int128 mqf = (l0 != 0) ? (mq + 1u) : mq;\n"
       << "            if ((l0 != 0 && mqf == 0) || mqf > kMN || mq > kMN) { c.status = 9; return {}; }\n"
       << "            fl = (mqf == 0) ? 0 : (-static_cast<__int128>(mqf - 1u) - 1);\n"
       << "            cl = (mq == 0) ? 0 : (-static_cast<__int128>(mq - 1u) - 1);\n"
       << "        }\n"
       << "        if (fl < olo) olo = fl;\n"
       << "        if (cl > ohi) ohi = cl;\n"
       << "    }\n"
       << "    NativeVal out{}; out.carrier = 3u; out.is_iv = true; out.iv_lo[0] = olo; out.iv_hi[0] = ohi;\n"
       << "    return out;\n"
       << "}\n\n"
       << "static NativeVal eval_organ_dispatch(NativeCtx& ctx, uint32_t oid, const NativeVal* args, size_t argc, const __int128* arr, size_t arr_len);\n\n";

    for (const auto& tgt : targets) {
        const auto& p = *tgt.ast;
        os << "static NativeVal eval_organ_" << tgt.dispatch_id
           << "(NativeCtx& ctx, const NativeVal* args, size_t argc, const __int128* arr, size_t arr_len) {\n"
           << "    (void)args; (void)argc; (void)arr; (void)arr_len;\n"
           << "    auto fn = [&](auto& self, int32_t nid) -> NativeVal {\n"
           << "        if (ctx.status != 0) return {};\n"
           << "        if (!tick_ok(ctx)) return {};\n"
           << "        switch (nid) {\n";
        for (size_t i = 0; i < p.nodes.size(); ++i) {
            const AstNode& n = p.nodes[i];
            uint64_t eff_m = (n.modulus != 0u) ? n.modulus : p.default_modulus;
            std::string imm_s = fmt_i64_literal(n.imm);
            os << "        case " << i << ": {\n";
            switch (n.op) {
                case AstOp::Lit:
                    if (n.carrier == CarrierTag::ModM) {
                        os << "            NativeVal v{}; v.carrier = 1u; v.modulus = " << eff_m << "ULL; v.lanes[0] = norm_mod(static_cast<__int128>(" << imm_s << "), " << eff_m << "ULL); return v;\n";
                    } else if (n.carrier == CarrierTag::IntervalQ64_64) {
                        os << "            NativeVal v{}; v.carrier = 3u; v.is_iv = true; v.iv_lo[0] = static_cast<__int128>(" << imm_s << ") << 64; v.iv_hi[0] = v.iv_lo[0]; return v;\n";
                    } else if (n.carrier == CarrierTag::ExactRat) {
                        os << "            NativeVal v{}; v.carrier = 2u; v.is_rat = true; v.rat_num[0] = static_cast<__int128>(" << imm_s << "); v.rat_den[0] = 1; v.lanes[0] = v.rat_num[0]; return v;\n";
                    } else {
                        os << "            NativeVal v{}; v.lanes[0] = static_cast<__int128>(" << imm_s << "); return v;\n";
                    }
                    break;
                case AstOp::Var:
                    os << "            if (" << static_cast<unsigned>(n.subop) << "u < argc) return args[" << static_cast<unsigned>(n.subop) << "u];\n"
                       << "            return ctx.slots[" << static_cast<unsigned>(n.subop) << "u];\n";
                    break;
                case AstOp::ArrLoad:
                    os << "            NativeVal ix = self(self, " << n.ch[0] << ");\n"
                       << "            if (ctx.status != 0) return {};\n"
                       << "            NativeVal v{}; v.lanes[0] = (ix.lanes[0] >= 0 && static_cast<size_t>(ix.lanes[0]) < arr_len) ? arr[static_cast<size_t>(ix.lanes[0])] : 0; return v;\n";
                    break;
                case AstOp::Alu2: {
                    os << "            NativeVal a = self(self, " << n.ch[0] << ");\n"
                       << "            NativeVal b = self(self, " << n.ch[1] << ");\n"
                       << "            if (ctx.status != 0) return {};\n";
                    auto aop = static_cast<AluOp>(n.subop);
                    if (n.carrier == CarrierTag::ModM) {
                        os << "            NativeVal r{};\n"
                           << "            __int128 na = norm_mod(a.lanes[0], " << eff_m << "ULL);\n"
                           << "            __int128 nb = norm_mod(b.lanes[0], " << eff_m << "ULL);\n";
                        if (aop == AluOp::Add) os << "            r.carrier = 1u; r.modulus = " << eff_m << "ULL; r.lanes[0] = (na + nb) % " << eff_m << "ULL;\n";
                        else if (aop == AluOp::Sub) os << "            r.carrier = 1u; r.modulus = " << eff_m << "ULL; r.lanes[0] = (na >= nb) ? (na - nb) : (" << eff_m << "ULL - (nb - na));\n";
                        else if (aop == AluOp::Mul) os << "            r.carrier = 1u; r.modulus = " << eff_m << "ULL; r.lanes[0] = static_cast<__int128>((static_cast<unsigned __int128>(na) * static_cast<unsigned __int128>(nb)) % " << eff_m << "ULL);\n";
                        else if (aop == AluOp::Div) os << "            { uint64_t inv = 0; if (!mod_inv(nb, " << eff_m << "ULL, inv)) { ctx.status = 7; return {}; } r.carrier = 1u; r.modulus = " << eff_m << "ULL; r.lanes[0] = static_cast<__int128>((static_cast<unsigned __int128>(na) * inv) % " << eff_m << "ULL); }\n";
                        else if (aop == AluOp::Lt) os << "            r.lanes[0] = (na < nb) ? 1 : 0;\n";
                        else if (aop == AluOp::Le) os << "            r.lanes[0] = (na <= nb) ? 1 : 0;\n";
                        else if (aop == AluOp::Eq) os << "            r.lanes[0] = (na == nb) ? 1 : 0;\n";
                        else if (aop == AluOp::Ne) os << "            r.lanes[0] = (na != nb) ? 1 : 0;\n";
                        os << "            return r;\n";
                    } else if (n.carrier == CarrierTag::ExactRat) {
                        os << "            return rat_alu(" << static_cast<int>(n.subop) << ", a, b, ctx);\n";
                    } else if (n.carrier == CarrierTag::IntervalQ64_64) {
                        if (aop != AluOp::Mul) os << "            NativeVal r{};\n";
                        os << "            __int128 al = a.is_iv ? a.iv_lo[0] : (a.lanes[0] << 64);\n"
                           << "            __int128 ah = a.is_iv ? a.iv_hi[0] : (a.lanes[0] << 64);\n"
                           << "            __int128 bl = b.is_iv ? b.iv_lo[0] : (b.lanes[0] << 64);\n"
                           << "            __int128 bh = b.is_iv ? b.iv_hi[0] : (b.lanes[0] << 64);\n";
                        if (aop == AluOp::Add) os << "            r.carrier = 3u; r.is_iv = true; if (__builtin_add_overflow(al, bl, &r.iv_lo[0]) || __builtin_add_overflow(ah, bh, &r.iv_hi[0])) { ctx.status = 9; return {}; }\n";
                        else if (aop == AluOp::Sub) os << "            r.carrier = 3u; r.is_iv = true; if (__builtin_sub_overflow(al, bh, &r.iv_lo[0]) || __builtin_sub_overflow(ah, bl, &r.iv_hi[0])) { ctx.status = 9; return {}; }\n";
                        else if (aop == AluOp::Mul) os << "            return iv_mul(al, ah, bl, bh, ctx);\n";
                        else if (aop == AluOp::Lt) os << "            r.lanes[0] = (ah < bl) ? 1 : ((al >= bh) ? 0 : 2);\n";
                        else if (aop == AluOp::Le) os << "            r.lanes[0] = (ah <= bl) ? 1 : ((al > bh) ? 0 : 2);\n";
                        else if (aop == AluOp::Eq) os << "            r.lanes[0] = (al == ah && bl == bh && al == bl) ? 1 : ((ah < bl || bh < al) ? 0 : 2);\n";
                        else if (aop == AluOp::Ne) os << "            r.lanes[0] = (ah < bl || bh < al) ? 1 : ((al == ah && bl == bh && al == bl) ? 0 : 2);\n";
                        os << "            return r;\n";
                    } else {
                        os << "            NativeVal r{};\n";
                        if (aop == AluOp::Add) os << "            if (__builtin_add_overflow(a.lanes[0], b.lanes[0], &r.lanes[0])) { ctx.status = 1; return {}; } return r;\n";
                        else if (aop == AluOp::Sub) os << "            if (__builtin_sub_overflow(a.lanes[0], b.lanes[0], &r.lanes[0])) { ctx.status = 1; return {}; } return r;\n";
                        else if (aop == AluOp::Mul) os << "            if (__builtin_mul_overflow(a.lanes[0], b.lanes[0], &r.lanes[0])) { ctx.status = 1; return {}; } return r;\n";
                        else if (aop == AluOp::Div) os << "            r.lanes[0] = ediv_i128(a.lanes[0], b.lanes[0], ctx); return r;\n";
                        else if (aop == AluOp::Mod) os << "            r.lanes[0] = emod_i128(a.lanes[0], b.lanes[0], ctx); return r;\n";
                        else if (aop == AluOp::BitAnd) os << "            r.lanes[0] = static_cast<__int128>(static_cast<unsigned __int128>(a.lanes[0]) & static_cast<unsigned __int128>(b.lanes[0])); return r;\n";
                        else if (aop == AluOp::BitXor) os << "            r.lanes[0] = static_cast<__int128>(static_cast<unsigned __int128>(a.lanes[0]) ^ static_cast<unsigned __int128>(b.lanes[0])); return r;\n";
                        else if (aop == AluOp::Shr) os << "            r.lanes[0] = fshr_i128(a.lanes[0], b.lanes[0]); return r;\n";
                        else if (aop == AluOp::Lt) os << "            r.lanes[0] = (a.lanes[0] < b.lanes[0]) ? 1 : 0; return r;\n";
                        else if (aop == AluOp::Le) os << "            r.lanes[0] = (a.lanes[0] <= b.lanes[0]) ? 1 : 0; return r;\n";
                        else if (aop == AluOp::Eq) os << "            r.lanes[0] = (a.lanes[0] == b.lanes[0]) ? 1 : 0; return r;\n";
                        else if (aop == AluOp::Ne) os << "            r.lanes[0] = (a.lanes[0] != b.lanes[0]) ? 1 : 0; return r;\n";
                    }
                    break;
                }
                case AstOp::Tuple: {
                    os << "            NativeVal t{}; t.carrier = " << static_cast<unsigned>(n.carrier)
                       << "u; t.modulus = " << eff_m << "ULL; t.arity = " << static_cast<unsigned>(n.subop)
                       << "u; t.is_rat = (t.carrier == 2u); t.is_iv = (t.carrier == 3u);\n";
                    for (uint8_t k = 0; k < n.subop; ++k) {
                        std::string ks = std::to_string(static_cast<unsigned>(k));
                        os << "            { NativeVal ek = self(self, " << n.ch[k] << "); if (ctx.status != 0) return {}; "
                           << "t.lanes[" << ks << "] = ek.lanes[0]; "
                           << "t.rat_num[" << ks << "] = ek.is_rat ? ek.rat_num[0] : ek.lanes[0]; "
                           << "t.rat_den[" << ks << "] = ek.is_rat ? ek.rat_den[0] : 1; "
                           << "t.iv_lo[" << ks << "] = ek.is_iv ? ek.iv_lo[0] : (ek.lanes[0] << 64); "
                           << "t.iv_hi[" << ks << "] = ek.is_iv ? ek.iv_hi[0] : (ek.lanes[0] << 64); }\n";
                    }
                    os << "            return t;\n";
                    break;
                }
                case AstOp::Proj: {
                    std::string cs = std::to_string(static_cast<unsigned>(n.subop));
                    os << "            NativeVal t = self(self, " << n.ch[0] << ");\n"
                       << "            if (ctx.status != 0) return {};\n"
                       << "            if (" << cs << "u >= t.arity) { ctx.status = 4; return {}; }\n"
                       << "            NativeVal r{}; r.carrier = t.carrier; r.modulus = t.modulus; r.is_rat = t.is_rat; r.is_iv = t.is_iv;\n"
                       << "            r.lanes[0] = t.lanes[" << cs << "u]; r.rat_num[0] = t.rat_num[" << cs << "u]; r.rat_den[0] = t.rat_den[" << cs << "u];\n"
                       << "            r.iv_lo[0] = t.iv_lo[" << cs << "u]; r.iv_hi[0] = t.iv_hi[" << cs << "u]; return r;\n";
                    break;
                }
                case AstOp::Let:
                    os << "            NativeVal b = self(self, " << n.ch[0] << "); if (ctx.status != 0) return {};\n"
                       << "            NativeVal sv = ctx.slots[" << static_cast<unsigned>(n.subop) << "u];\n"
                       << "            ctx.slots[" << static_cast<unsigned>(n.subop) << "u] = b;\n"
                       << "            NativeVal r = self(self, " << n.ch[1] << ");\n"
                       << "            ctx.slots[" << static_cast<unsigned>(n.subop) << "u] = sv; return r;\n";
                    break;
                case AstOp::Select: {
                    const AstNode& cn = p.nodes[static_cast<size_t>(n.ch[0])];
                    os << "            NativeVal c = self(self, " << n.ch[0] << "); if (ctx.status != 0) return {};\n";
                    if (cn.carrier == CarrierTag::IntervalQ64_64) {
                        os << "            if (c.lanes[0] == 2) {\n"
                           << "                NativeVal t = self(self, " << n.ch[1] << "); if (ctx.status != 0) return {};\n"
                           << "                NativeVal f = self(self, " << n.ch[2] << "); if (ctx.status != 0) return {};\n"
                           << "                __int128 tl = t.is_iv ? t.iv_lo[0] : (t.lanes[0] << 64), th = t.is_iv ? t.iv_hi[0] : (t.lanes[0] << 64);\n"
                           << "                __int128 fl = f.is_iv ? f.iv_lo[0] : (f.lanes[0] << 64), fh = f.is_iv ? f.iv_hi[0] : (f.lanes[0] << 64);\n"
                           << "                NativeVal r{}; r.carrier = 3u; r.is_iv = true; r.iv_lo[0] = (tl < fl ? tl : fl); r.iv_hi[0] = (th > fh ? th : fh); return r;\n"
                           << "            }\n";
                    }
                    os << "            return (c.lanes[0] != 0) ? self(self, " << n.ch[1] << ") : self(self, " << n.ch[2] << ");\n";
                    break;
                }
                case AstOp::ForRange:
                    os << "            NativeVal lo = self(self, " << n.ch[0] << "); if (ctx.status != 0) return {};\n"
                       << "            NativeVal hi = self(self, " << n.ch[1] << "); if (ctx.status != 0) return {};\n"
                       << "            NativeVal acc = self(self, " << n.ch[2] << "); if (ctx.status != 0) return {};\n"
                       << "            NativeVal si = ctx.slots[" << static_cast<unsigned>(n.subop) << "u], sa = ctx.slots[" << static_cast<unsigned>(n.subop + 1u) << "u];\n"
                       << "            for (__int128 i = lo.lanes[0]; i <= hi.lanes[0]; ++i) {\n"
                       << "                if (ctx.ticks > ctx.fuel) { ctx.status = 2; break; }\n"
                       << "                ctx.slots[" << static_cast<unsigned>(n.subop) << "u].lanes[0] = i;\n"
                       << "                ctx.slots[" << static_cast<unsigned>(n.subop + 1u) << "u] = acc;\n"
                       << "                acc = self(self, " << n.ch[3] << ");\n"
                       << "                if (ctx.status != 0) break;\n"
                       << "            }\n"
                       << "            ctx.slots[" << static_cast<unsigned>(n.subop) << "u] = si; ctx.slots[" << static_cast<unsigned>(n.subop + 1u) << "u] = sa;\n"
                       << "            return acc;\n";
                    break;
                case AstOp::WhileLoop:
                    os << "            NativeVal acc = self(self, " << n.ch[1] << "); if (ctx.status != 0) return {};\n"
                       << "            NativeVal sv = ctx.slots[" << static_cast<unsigned>(n.subop) << "u];\n"
                       << "            ctx.slots[" << static_cast<unsigned>(n.subop) << "u] = acc;\n"
                       << "            NativeVal pv = self(self, " << n.ch[3] << "); if (ctx.status != 0) { ctx.slots[" << static_cast<unsigned>(n.subop) << "u] = sv; return {}; }\n"
                       << "            if (pv.lanes[0] < 0) { ctx.slots[" << static_cast<unsigned>(n.subop) << "u] = sv; ctx.status = 3; return {}; }\n"
                       << "            while (ctx.status == 0) {\n"
                       << "                NativeVal c = self(self, " << n.ch[0] << "); if (ctx.status != 0) break;\n"
                       << "                if (c.lanes[0] == 0) break;\n"
                       << "                NativeVal nx = self(self, " << n.ch[2] << "); if (ctx.status != 0) break;\n"
                       << "                ctx.slots[" << static_cast<unsigned>(n.subop) << "u] = nx;\n"
                       << "                NativeVal cv = self(self, " << n.ch[3] << "); if (ctx.status != 0) break;\n"
                       << "                if (cv.lanes[0] < 0 || cv.lanes[0] >= pv.lanes[0]) { ctx.status = 3; break; }\n"
                       << "                pv = cv; acc = nx;\n"
                       << "            }\n"
                       << "            ctx.slots[" << static_cast<unsigned>(n.subop) << "u] = sv; return acc;\n";
                    break;
                case AstOp::CallOrgan: {
                    uint32_t tid = static_cast<uint32_t>(n.imm);
                    os << "            if (ctx.depth >= 32u) { ctx.status = 2; return {}; }\n"
                       << "            NativeVal cargs[4]{}; size_t cargc = 0;\n";
                    for (int k = 0; k < 4; ++k) {
                        if (n.ch[static_cast<size_t>(k)] >= 0) {
                            os << "            cargs[" << k << "] = self(self, " << n.ch[static_cast<size_t>(k)] << "); if (ctx.status != 0) return {}; cargc = " << (k + 1) << ";\n";
                        }
                    }
                    os << "            ++ctx.depth; NativeVal cr = eval_organ_dispatch(ctx, " << tid << "u, cargs, cargc, arr, arr_len); --ctx.depth; return cr;\n";
                    break;
                }
                case AstOp::AllocBuf:
                    os << "            NativeVal lv = self(self, " << n.ch[0] << "); if (ctx.status != 0) return {};\n"
                       << "            NativeVal iv{};\n";
                    if (n.ch[1] >= 0) os << "            iv = self(self, " << n.ch[1] << "); if (ctx.status != 0) return {};\n";
                    os << "            if (lv.lanes[0] < 0 || lv.lanes[0] > 1048576) { ctx.status = 5; return {}; }\n"
                       << "            uint32_t bid = static_cast<uint32_t>(ctx.bufs.size());\n"
                       << "            ctx.bufs.emplace_back(static_cast<size_t>(lv.lanes[0]), iv.lanes[0]);\n"
                       << "            NativeVal r{}; r.lanes[0] = static_cast<__int128>(bid); return r;\n";
                    break;
                case AstOp::BufLoad:
                    os << "            NativeVal bv = self(self, " << n.ch[0] << "); if (ctx.status != 0) return {};\n"
                       << "            NativeVal ix = self(self, " << n.ch[1] << "); if (ctx.status != 0) return {};\n"
                       << "            if (bv.lanes[0] < 0 || static_cast<size_t>(bv.lanes[0]) >= ctx.bufs.size()) { ctx.status = 5; return {}; }\n"
                       << "            const auto& bf = ctx.bufs[static_cast<size_t>(bv.lanes[0])];\n"
                       << "            if (ix.lanes[0] < 0 || static_cast<size_t>(ix.lanes[0]) >= bf.size()) { ctx.status = 5; return {}; }\n"
                       << "            NativeVal r{}; r.lanes[0] = bf[static_cast<size_t>(ix.lanes[0])]; return r;\n";
                    break;
                case AstOp::Store:
                    os << "            NativeVal bv = self(self, " << n.ch[0] << "); if (ctx.status != 0) return {};\n"
                       << "            NativeVal ix = self(self, " << n.ch[1] << "); if (ctx.status != 0) return {};\n"
                       << "            NativeVal vv = self(self, " << n.ch[2] << "); if (ctx.status != 0) return {};\n"
                       << "            if (bv.lanes[0] < 0 || static_cast<size_t>(bv.lanes[0]) >= ctx.bufs.size()) { ctx.status = 5; return {}; }\n"
                       << "            auto& bf = ctx.bufs[static_cast<size_t>(bv.lanes[0])];\n"
                       << "            if (ix.lanes[0] < 0 || static_cast<size_t>(ix.lanes[0]) >= bf.size()) { ctx.status = 5; return {}; }\n"
                       << "            bf[static_cast<size_t>(ix.lanes[0])] = vv.lanes[0]; return vv;\n";
                    break;
                case AstOp::BufLen:
                    os << "            NativeVal bv = self(self, " << n.ch[0] << "); if (ctx.status != 0) return {};\n"
                       << "            if (bv.lanes[0] < 0 || static_cast<size_t>(bv.lanes[0]) >= ctx.bufs.size()) { ctx.status = 5; return {}; }\n"
                       << "            NativeVal r{}; r.lanes[0] = static_cast<__int128>(ctx.bufs[static_cast<size_t>(bv.lanes[0])].size()); return r;\n";
                    break;
            }
            os << "        }\n";
        }
        os << "        default: ctx.status = 4; return {};\n"
           << "        }\n"
           << "    };\n"
           << "    return fn(fn, " << p.root << ");\n"
           << "}\n\n";
    }

    os << "static NativeVal eval_organ_dispatch(NativeCtx& ctx, uint32_t oid, const NativeVal* args, size_t argc, const __int128* arr, size_t arr_len) {\n"
       << "    (void)ctx; (void)args; (void)argc; (void)arr; (void)arr_len;\n"
       << "    switch (oid) {\n";
    for (const auto& tgt : targets) {
        os << "        case " << tgt.dispatch_id << "u: return eval_organ_" << tgt.dispatch_id << "(ctx, args, argc, arr, arr_len);\n";
    }
    os << "        default: ctx.status = 4; return {};\n"
       << "    }\n"
       << "}\n\n"
       << "} // namespace\n\n"
       << "extern \"C\" {\n\n"
       << "int64_t fn_native_eval(uint32_t organ_id, int64_t x0, int64_t x1, int32_t* st_out) {\n"
       << "    NativeCtx ctx{};\n"
       << "    NativeVal args[2]{};\n"
       << "    args[0].lanes[0] = static_cast<__int128>(x0); args[0].iv_lo[0] = static_cast<__int128>(x0) << 64; args[0].iv_hi[0] = args[0].iv_lo[0]; args[0].rat_num[0] = x0; args[0].rat_den[0] = 1; args[0].is_rat = true;\n"
       << "    args[1].lanes[0] = static_cast<__int128>(x1); args[1].iv_lo[0] = static_cast<__int128>(x1) << 64; args[1].iv_hi[0] = args[1].iv_lo[0]; args[1].rat_num[0] = x1; args[1].rat_den[0] = 1; args[1].is_rat = true;\n"
       << "    NativeVal r = eval_organ_dispatch(ctx, organ_id, args, 2u, nullptr, 0u);\n"
       << "    if (st_out) *st_out = ctx.status;\n"
       << "    return r.is_iv ? static_cast<int64_t>(r.iv_lo[0]) : static_cast<int64_t>(r.lanes[0]);\n"
       << "}\n\n"
       << "void fn_native_eval_rat(uint32_t organ_id, int64_t n0, int64_t d0, int64_t n1, int64_t d1,\n"
       << "                        int64_t* num_out, int64_t* den_out, int32_t* st_out) {\n"
       << "    NativeCtx ctx{};\n"
       << "    NativeVal args[2]{};\n"
       << "    args[0] = make_rat_norm(n0, d0, ctx);\n"
       << "    args[1] = make_rat_norm(n1, d1, ctx);\n"
       << "    NativeVal r{};\n"
       << "    if (ctx.status == 0) r = eval_organ_dispatch(ctx, organ_id, args, 2u, nullptr, 0u);\n"
       << "    if (st_out) *st_out = ctx.status;\n"
       << "    if (num_out) *num_out = static_cast<int64_t>(r.is_rat ? r.rat_num[0] : r.lanes[0]);\n"
       << "    if (den_out) *den_out = static_cast<int64_t>(r.is_rat ? r.rat_den[0] : 1);\n"
       << "}\n\n"
       << "int32_t fn_native_eval_full(uint32_t organ_id, const FnNativeFullVal* args, uint32_t argc,\n"
       << "                            const int64_t* arr, uint32_t arr_len, FnNativeFullVal* out) {\n"
       << "    NativeCtx ctx{};\n"
       << "    NativeVal nargs[8]{};\n"
       << "    uint32_t uc = std::min<uint32_t>(argc, 8u);\n"
       << "    for (uint32_t i = 0u; i < uc; ++i) {\n"
       << "        nargs[i].carrier = args[i].carrier; nargs[i].arity = args[i].arity;\n"
       << "        nargs[i].is_rat = (args[i].is_rat != 0u); nargs[i].is_iv = (args[i].is_iv != 0u);\n"
       << "        nargs[i].modulus = args[i].modulus;\n"
       << "        for (int k = 0; k < 4; ++k) {\n"
       << "            nargs[i].lanes[k] = unpack_i128(args[i].lanes[k]);\n"
       << "            nargs[i].rat_num[k] = unpack_i128(args[i].rat_num[k]);\n"
       << "            nargs[i].rat_den[k] = unpack_i128(args[i].rat_den[k]);\n"
       << "            nargs[i].iv_lo[k] = unpack_i128(args[i].iv_lo[k]);\n"
       << "            nargs[i].iv_hi[k] = unpack_i128(args[i].iv_hi[k]);\n"
       << "        }\n"
       << "    }\n"
       << "    std::vector<__int128> narr(arr_len);\n"
       << "    for (uint32_t i = 0u; i < arr_len; ++i) narr[i] = static_cast<__int128>(arr[i]);\n"
       << "    NativeVal r = eval_organ_dispatch(ctx, organ_id, nargs, uc, narr.empty() ? nullptr : narr.data(), narr.size());\n"
       << "    if (out) {\n"
       << "        out->carrier = r.carrier; out->arity = r.arity; out->is_rat = r.is_rat ? 1u : 0u;\n"
       << "        out->is_iv = r.is_iv ? 1u : 0u; out->modulus = r.modulus;\n"
       << "        for (int k = 0; k < 4; ++k) {\n"
       << "            out->lanes[k] = pack_i128(r.lanes[k]);\n"
       << "            out->rat_num[k] = pack_i128(r.rat_num[k]);\n"
       << "            out->rat_den[k] = pack_i128(r.rat_den[k]);\n"
       << "            out->iv_lo[k] = pack_i128(r.iv_lo[k]);\n"
       << "            out->iv_hi[k] = pack_i128(r.iv_hi[k]);\n"
       << "        }\n"
       << "    }\n"
       << "    g_last_native_ticks = ctx.ticks;\n"
       << "    return ctx.status;\n"
       << "}\n\n"
       << "uint64_t fn_native_last_ticks() { return g_last_native_ticks; }\n\n"
       << "int32_t fn_eval_routed_task_full(uint32_t task_id, const FnNativeFullVal* args, uint32_t argc,\n"
       << "                                 const int64_t* arr, uint32_t arr_len, FnNativeFullVal* out) {\n"
       << "    NativeCtx ctx{};\n"
       << "    uint32_t oid = 0u;\n"
       << "    int64_t lo = 0;\n"
       << "    int64_t hi = -1;\n"
       << "    uint64_t max_tk = 0u;\n"
       << "    switch (task_id) {\n";
    for (const auto& rt : routed_targets) {
        os << "        case " << rt.task_id << "u: oid = " << rt.organ_id << "u; lo = " << fmt_i64_literal(rt.domain_lo)
           << "; hi = " << fmt_i64_literal(rt.domain_hi) << "; max_tk = " << rt.max_ticks << "ULL; break;\n";
    }
    os << "        default: return 4;\n"
       << "    }\n"
       << "    ctx.fuel = max_tk;\n"
       << "    NativeVal nargs[8]{};\n"
       << "    uint32_t uc = std::min<uint32_t>(argc, 8u);\n"
       << "    for (uint32_t i = 0u; i < uc; ++i) {\n"
       << "        __int128 lane0 = unpack_i128(args[i].lanes[0]);\n"
       << "        if (lane0 < static_cast<__int128>(lo) || lane0 > static_cast<__int128>(hi)) {\n"
       << "            return 5;\n"
       << "        }\n"
       << "        nargs[i].carrier = args[i].carrier; nargs[i].arity = args[i].arity;\n"
       << "        nargs[i].is_rat = (args[i].is_rat != 0u); nargs[i].is_iv = (args[i].is_iv != 0u);\n"
       << "        nargs[i].modulus = args[i].modulus;\n"
       << "        for (int k = 0; k < 4; ++k) {\n"
       << "            nargs[i].lanes[k] = unpack_i128(args[i].lanes[k]);\n"
       << "            nargs[i].rat_num[k] = unpack_i128(args[i].rat_num[k]);\n"
       << "            nargs[i].rat_den[k] = unpack_i128(args[i].rat_den[k]);\n"
       << "            nargs[i].iv_lo[k] = unpack_i128(args[i].iv_lo[k]);\n"
       << "            nargs[i].iv_hi[k] = unpack_i128(args[i].iv_hi[k]);\n"
       << "        }\n"
       << "    }\n"
       << "    std::vector<__int128> narr(arr_len);\n"
       << "    for (uint32_t i = 0u; i < arr_len; ++i) narr[i] = static_cast<__int128>(arr[i]);\n"
       << "    NativeVal r = eval_organ_dispatch(ctx, oid, nargs, uc, narr.empty() ? nullptr : narr.data(), narr.size());\n"
       << "    if (out) {\n"
       << "        out->carrier = r.carrier; out->arity = r.arity; out->is_rat = r.is_rat ? 1u : 0u;\n"
       << "        out->is_iv = r.is_iv ? 1u : 0u; out->modulus = r.modulus;\n"
       << "        for (int k = 0; k < 4; ++k) {\n"
       << "            out->lanes[k] = pack_i128(r.lanes[k]);\n"
       << "            out->rat_num[k] = pack_i128(r.rat_num[k]);\n"
       << "            out->rat_den[k] = pack_i128(r.rat_den[k]);\n"
       << "            out->iv_lo[k] = pack_i128(r.iv_lo[k]);\n"
       << "            out->iv_hi[k] = pack_i128(r.iv_hi[k]);\n"
       << "        }\n"
       << "    }\n"
       << "    g_last_native_ticks = ctx.ticks;\n"
       << "    return ctx.status;\n"
       << "}\n\n"
       << "} // extern \"C\"\n";
    return os.str();
}

inline FnNativeFullVal runtime_val_to_full_abi(const RuntimeVal& rv) {
    auto big_to_i128 = [](int8_t sgn, const BigUInt& bu) -> __int128 {
        if (sgn == 0 || bu.is_zero()) return 0;
        unsigned __int128 mag = 0u;
        for (size_t i = 0; i < bu.limbs.size() && i < 4u; ++i) {
            mag |= (static_cast<unsigned __int128>(bu.limbs[i]) << (i * 32u));
        }
        return (sgn < 0) ? (-static_cast<__int128>(mag - 1u) - 1) : static_cast<__int128>(mag);
    };
    FnNativeFullVal out{};
    out.carrier = static_cast<uint8_t>(rv.carrier);
    out.arity = rv.arity;
    out.is_rat = (rv.carrier == CarrierTag::ExactRat) ? 1u : 0u;
    out.is_iv = (rv.carrier == CarrierTag::IntervalQ64_64) ? 1u : 0u;
    out.modulus = rv.modulus;
    for (int k = 0; k < 4; ++k) {
        out.lanes[k] = pack_i128_abi(rv.lanes[k]);
        const ExactRat& rk = (k == 0) ? rv.rat : rv.rat_lanes[k];
        out.rat_num[k] = pack_i128_abi(big_to_i128(rk.sign, rk.num));
        out.rat_den[k] = pack_i128_abi(big_to_i128(1, rk.den));
        const IntervalQ64_64& ik = (k == 0) ? rv.iv : rv.iv_lanes[k];
        out.iv_lo[k] = pack_i128_abi(ik.lo);
        out.iv_hi[k] = pack_i128_abi(ik.hi);
    }
    return out;
}

inline bool compare_vm_vs_native_full(
    const VmExecResult& vm,
    int32_t st_so,
    const FnNativeFullVal& out_so,
    std::string& err) {
    if (st_so != static_cast<int32_t>(vm.status)) {
        err = "status mismatch so=" + std::to_string(st_so) + " vm=" + std::to_string(static_cast<int>(vm.status));
        return false;
    }
    if (vm.status != ExecStatus::Ok) return true;
    if (out_so.arity != vm.val.arity) {
        err = "arity mismatch so=" + std::to_string(out_so.arity) + " vm=" + std::to_string(vm.val.arity);
        return false;
    }
    FnNativeFullVal vm_full = runtime_val_to_full_abi(vm.val);
    for (uint8_t k = 0; k < vm.val.arity && k < 4u; ++k) {
        if (vm.val.carrier == CarrierTag::IntervalQ64_64) {
            if (unpack_i128_abi(out_so.iv_lo[k]) != unpack_i128_abi(vm_full.iv_lo[k]) ||
                unpack_i128_abi(out_so.iv_hi[k]) != unpack_i128_abi(vm_full.iv_hi[k])) {
                err = "interval [iv_lo, iv_hi] mismatch at lane " + std::to_string(k);
                return false;
            }
        } else if (vm.val.carrier == CarrierTag::ExactRat) {
            if (unpack_i128_abi(out_so.rat_num[k]) != unpack_i128_abi(vm_full.rat_num[k]) ||
                unpack_i128_abi(out_so.rat_den[k]) != unpack_i128_abi(vm_full.rat_den[k])) {
                err = "ExactRat mismatch at lane " + std::to_string(k);
                return false;
            }
        } else {
            if (unpack_i128_abi(out_so.lanes[k]) != unpack_i128_abi(vm_full.lanes[k])) {
                err = "lane[" + std::to_string(k) + "] integer mismatch";
                return false;
            }
        }
    }
    return true;
}

} // namespace fn_shared

#pragma once

#include "unified_ast_vm.hpp"

#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace fn_shared {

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
    std::vector<const OrganPayload*> active_organs;
    for (const auto& o : state.organs) {
        if (o.topo == TopoKind::PolySchema) continue; // Abstract TypeVar schema; instantiated children emit C++
        if (o.ast.root >= 0 && !o.ast.nodes.empty()) {
            validate_ast_for_codegen(o.ast, o.ast.root, &state.organs);
            active_organs.push_back(&o);
        }
    }

    std::ostringstream os;
    os << "// Auto-generated FN Unified Shared-Kernel Native C++20 Module\n"
       << "// Supports Int128, ModM, ExactRat, IntervalQ64_64, & DSL-Memory with exact trap parity.\n"
       << "#include <array>\n"
       << "#include <cstdint>\n"
       << "#include <vector>\n\n"
       << "extern \"C\" {\n\n"
       << "namespace {\n\n"
       << "static constexpr __int128 kI128Min = static_cast<__int128>(static_cast<unsigned __int128>(1) << 127);\n"
       << "static constexpr __int128 kI128Max = static_cast<__int128>((static_cast<unsigned __int128>(1) << 127) - 1u);\n\n"
       << "struct NativeVal {\n"
       << "    uint8_t arity{1};\n"
       << "    std::array<__int128, 4> lanes{};\n"
       << "    __int128 iv_lo{0}, iv_hi{0};\n"
       << "    bool is_iv{false};\n"
       << "    __int128 rat_num{0}, rat_den{1};\n"
       << "    bool is_rat{false};\n"
       << "};\n\n"
       << "struct NativeCtx {\n"
       << "    uint64_t ticks{0};\n"
       << "    uint64_t fuel{50000000ULL};\n"
       << "    uint32_t depth{0};\n"
       << "    std::array<NativeVal, 16> slots{};\n"
       << "    std::vector<std::vector<__int128>> bufs{};\n"
       << "    int status{0};\n"
       << "};\n\n"
       << "inline bool tick_ok(NativeCtx& c) noexcept {\n"
       << "    if (++c.ticks > c.fuel) { c.status = 2; return false; }\n"
       << "    return true;\n"
       << "}\n\n"
       << "inline __int128 ediv_i128(__int128 a, __int128 b, NativeCtx& c) noexcept {\n"
       << "    if (b == 0) return 0;\n"
       << "    if (a == kI128Min && b == -1) { c.status = 1; return 0; }\n"
       << "    __int128 q = a / b, r = a % b;\n"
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
       << "    if (num == 0) { NativeVal v{}; v.is_rat = true; v.rat_num = 0; v.rat_den = 1; return v; }\n"
       << "    if (den < 0) {\n"
       << "        if (num == kI128Min || den == kI128Min) { c.status = 1; return {}; }\n"
       << "        num = -num; den = -den;\n"
       << "    }\n"
       << "    unsigned __int128 un = (num < 0) ? (static_cast<unsigned __int128>(-(num + 1)) + 1u) : static_cast<unsigned __int128>(num);\n"
       << "    unsigned __int128 ud = static_cast<unsigned __int128>(den);\n"
       << "    unsigned __int128 g = gcd_u128(un, ud);\n"
       << "    if (g > 1u) { num /= static_cast<__int128>(g); den /= static_cast<__int128>(g); }\n"
       << "    NativeVal v{}; v.is_rat = true; v.rat_num = num; v.rat_den = den; v.lanes[0] = (num / den);\n"
       << "    return v;\n"
       << "}\n\n"
       << "inline NativeVal rat_alu(int subop, const NativeVal& a, const NativeVal& b, NativeCtx& c) noexcept {\n"
       << "    __int128 an = a.is_rat ? a.rat_num : a.lanes[0], ad = a.is_rat ? a.rat_den : 1;\n"
       << "    __int128 bn = b.is_rat ? b.rat_num : b.lanes[0], bd = b.is_rat ? b.rat_den : 1;\n"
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
       << "    NativeVal out{}; out.is_iv = true; out.iv_lo = olo; out.iv_hi = ohi;\n"
       << "    return out;\n"
       << "}\n\n"
       << "static NativeVal eval_organ_dispatch(NativeCtx& ctx, uint32_t oid, const NativeVal* args, size_t argc, const __int128* arr, size_t arr_len);\n\n";

    for (const OrganPayload* op : active_organs) {
        const auto& p = op->ast;
        os << "static NativeVal eval_organ_" << op->id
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
                        os << "            NativeVal v{}; v.lanes[0] = norm_mod(static_cast<__int128>(" << imm_s << "), " << eff_m << "ULL); return v;\n";
                    } else if (n.carrier == CarrierTag::IntervalQ64_64) {
                        os << "            NativeVal v{}; v.is_iv = true; v.iv_lo = static_cast<__int128>(" << imm_s << ") << 64; v.iv_hi = v.iv_lo; return v;\n";
                    } else if (n.carrier == CarrierTag::ExactRat) {
                        os << "            NativeVal v{}; v.is_rat = true; v.rat_num = static_cast<__int128>(" << imm_s << "); v.rat_den = 1; v.lanes[0] = v.rat_num; return v;\n";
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
                        if (aop == AluOp::Add) os << "            r.lanes[0] = (na + nb) % " << eff_m << "ULL;\n";
                        else if (aop == AluOp::Sub) os << "            r.lanes[0] = (na >= nb) ? (na - nb) : (" << eff_m << "ULL - (nb - na));\n";
                        else if (aop == AluOp::Mul) os << "            r.lanes[0] = static_cast<__int128>((static_cast<unsigned __int128>(na) * static_cast<unsigned __int128>(nb)) % " << eff_m << "ULL);\n";
                        else if (aop == AluOp::Div) os << "            { uint64_t inv = 0; if (!mod_inv(nb, " << eff_m << "ULL, inv)) { ctx.status = 7; return {}; } r.lanes[0] = static_cast<__int128>((static_cast<unsigned __int128>(na) * inv) % " << eff_m << "ULL); }\n";
                        else if (aop == AluOp::Lt) os << "            r.lanes[0] = (na < nb) ? 1 : 0;\n";
                        else if (aop == AluOp::Le) os << "            r.lanes[0] = (na <= nb) ? 1 : 0;\n";
                        else if (aop == AluOp::Eq) os << "            r.lanes[0] = (na == nb) ? 1 : 0;\n";
                        else if (aop == AluOp::Ne) os << "            r.lanes[0] = (na != nb) ? 1 : 0;\n";
                        os << "            return r;\n";
                    } else if (n.carrier == CarrierTag::ExactRat) {
                        os << "            return rat_alu(" << static_cast<int>(n.subop) << ", a, b, ctx);\n";
                    } else if (n.carrier == CarrierTag::IntervalQ64_64) {
                        if (aop != AluOp::Mul) os << "            NativeVal r{};\n";
                        os << "            __int128 al = a.is_iv ? a.iv_lo : (a.lanes[0] << 64);\n"
                           << "            __int128 ah = a.is_iv ? a.iv_hi : (a.lanes[0] << 64);\n"
                           << "            __int128 bl = b.is_iv ? b.iv_lo : (b.lanes[0] << 64);\n"
                           << "            __int128 bh = b.is_iv ? b.iv_hi : (b.lanes[0] << 64);\n";
                        if (aop == AluOp::Add) os << "            r.is_iv = true; if (__builtin_add_overflow(al, bl, &r.iv_lo) || __builtin_add_overflow(ah, bh, &r.iv_hi)) { ctx.status = 9; return {}; }\n";
                        else if (aop == AluOp::Sub) os << "            r.is_iv = true; if (__builtin_sub_overflow(al, bh, &r.iv_lo) || __builtin_sub_overflow(ah, bl, &r.iv_hi)) { ctx.status = 9; return {}; }\n";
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
                        else if (aop == AluOp::BitAnd) os << "            r.lanes[0] = static_cast<int64_t>(a.lanes[0]) & static_cast<int64_t>(b.lanes[0]); return r;\n";
                        else if (aop == AluOp::BitXor) os << "            r.lanes[0] = static_cast<int64_t>(a.lanes[0]) ^ static_cast<int64_t>(b.lanes[0]); return r;\n";
                        else if (aop == AluOp::Shr) os << "            r.lanes[0] = fshr_i128(a.lanes[0], b.lanes[0]); return r;\n";
                        else if (aop == AluOp::Lt) os << "            r.lanes[0] = (a.lanes[0] < b.lanes[0]) ? 1 : 0; return r;\n";
                        else if (aop == AluOp::Le) os << "            r.lanes[0] = (a.lanes[0] <= b.lanes[0]) ? 1 : 0; return r;\n";
                        else if (aop == AluOp::Eq) os << "            r.lanes[0] = (a.lanes[0] == b.lanes[0]) ? 1 : 0; return r;\n";
                        else if (aop == AluOp::Ne) os << "            r.lanes[0] = (a.lanes[0] != b.lanes[0]) ? 1 : 0; return r;\n";
                    }
                    break;
                }
                case AstOp::Tuple: {
                    os << "            NativeVal t{}; t.arity = " << static_cast<unsigned>(n.subop) << "u;\n";
                    for (uint8_t k = 0; k < n.subop; ++k) {
                        os << "            t.lanes[" << static_cast<unsigned>(k) << "u] = self(self, " << n.ch[k] << ").lanes[0]; if (ctx.status != 0) return {};\n";
                    }
                    os << "            return t;\n";
                    break;
                }
                case AstOp::Proj:
                    os << "            NativeVal t = self(self, " << n.ch[0] << ");\n"
                       << "            if (ctx.status != 0) return {};\n"
                       << "            if (" << static_cast<unsigned>(n.subop) << "u >= t.arity) { ctx.status = 4; return {}; }\n"
                       << "            NativeVal r{}; r.lanes[0] = t.lanes[" << static_cast<unsigned>(n.subop) << "u]; return r;\n";
                    break;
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
                           << "                __int128 tl = t.is_iv ? t.iv_lo : (t.lanes[0] << 64), th = t.is_iv ? t.iv_hi : (t.lanes[0] << 64);\n"
                           << "                __int128 fl = f.is_iv ? f.iv_lo : (f.lanes[0] << 64), fh = f.is_iv ? f.iv_hi : (f.lanes[0] << 64);\n"
                           << "                NativeVal r{}; r.is_iv = true; r.iv_lo = (tl < fl ? tl : fl); r.iv_hi = (th > fh ? th : fh); return r;\n"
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
    for (const OrganPayload* op : active_organs) {
        os << "        case " << op->id << "u: return eval_organ_" << op->id << "(ctx, args, argc, arr, arr_len);\n";
    }
    os << "        default: ctx.status = 4; return {};\n"
       << "    }\n"
       << "}\n\n"
       << "} // namespace\n\n"
       << "int64_t fn_native_eval(uint32_t organ_id, int64_t x0, int64_t x1, int32_t* st_out) {\n"
       << "    NativeCtx ctx{};\n"
       << "    NativeVal args[2]{};\n"
       << "    args[0].lanes[0] = static_cast<__int128>(x0); args[0].iv_lo = static_cast<__int128>(x0) << 64; args[0].iv_hi = args[0].iv_lo; args[0].rat_num = x0; args[0].rat_den = 1; args[0].is_rat = true;\n"
       << "    args[1].lanes[0] = static_cast<__int128>(x1); args[1].iv_lo = static_cast<__int128>(x1) << 64; args[1].iv_hi = args[1].iv_lo; args[1].rat_num = x1; args[1].rat_den = 1; args[1].is_rat = true;\n"
       << "    NativeVal r = eval_organ_dispatch(ctx, organ_id, args, 2u, nullptr, 0u);\n"
       << "    if (st_out) *st_out = ctx.status;\n"
       << "    return r.is_iv ? static_cast<int64_t>(r.iv_lo) : static_cast<int64_t>(r.lanes[0]);\n"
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
       << "    if (num_out) *num_out = static_cast<int64_t>(r.is_rat ? r.rat_num : r.lanes[0]);\n"
       << "    if (den_out) *den_out = static_cast<int64_t>(r.is_rat ? r.rat_den : 1);\n"
       << "}\n\n"
       << "} // extern \"C\"\n";
    return os.str();
}

} // namespace fn_shared

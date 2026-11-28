#pragma once

#include "fn_shared_bridge.hpp"

#include <map>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace fn_tridomain {

struct AntiUnifyResult {
    fn_shared::AstProgram schema{};
    uint32_t type_var_count{0};
    uint32_t hole_count{0};
    std::vector<fn_shared::AstProgram> hole_fillers_a{};
    std::vector<fn_shared::AstProgram> hole_fillers_b{};
};

struct CarrierBindingSpec {
    fn_shared::CarrierTag carrier{fn_shared::CarrierTag::ModM};
    uint64_t modulus{0};
    std::vector<fn_shared::AstProgram> hole_fillers{};
};

struct InstantiatedSchemaResult {
    fn_shared::AstProgram concrete_ast{};
    uint64_t adapter_bits{0};
    uint64_t adapter_ticks{0};
};

namespace detail_au {

inline fn_shared::AstProgram extract_sub_program(const fn_shared::AstProgram& src, int32_t root_nid) {
    fn_shared::AstProgram out;
    out.param_argc = src.param_argc;
    out.return_arity = src.return_arity;
    out.dsl_tier = src.dsl_tier;
    out.default_carrier = src.default_carrier;
    out.default_modulus = src.default_modulus;
    std::map<int32_t, int32_t> remap;
    auto copy_rec = [&](auto& self, int32_t nid) -> int32_t {
        if (nid < 0) return -1;
        auto it = remap.find(nid);
        if (it != remap.end()) return it->second;
        fn_shared::AstNode nd = src.nodes[static_cast<size_t>(nid)];
        for (int k = 0; k < 4; ++k) nd.ch[static_cast<size_t>(k)] = self(self, nd.ch[static_cast<size_t>(k)]);
        int32_t id = out.add(nd);
        remap[nid] = id;
        return id;
    };
    out.root = copy_rec(copy_rec, root_nid);
    return out;
}

} // namespace detail_au

inline AntiUnifyResult anti_unify_pair(const fn_shared::AstProgram& a, const fn_shared::AstProgram& b) {
    if (a.root < 0 || b.root < 0) throw std::runtime_error("anti_unify_pair requires valid roots");
    AntiUnifyResult res;
    res.schema.param_argc = std::max(a.param_argc, b.param_argc);
    res.schema.return_arity = a.return_arity;
    res.schema.dsl_tier = (a.dsl_tier == fn_shared::DslTier::Memory15 || b.dsl_tier == fn_shared::DslTier::Memory15)
        ? fn_shared::DslTier::Memory15 : fn_shared::DslTier::Core11;
    res.schema.default_carrier = (a.default_carrier == b.default_carrier && a.default_modulus == b.default_modulus)
        ? a.default_carrier : fn_shared::CarrierTag::TypeVar;
    res.schema.default_modulus = (res.schema.default_carrier == fn_shared::CarrierTag::TypeVar) ? 0u : a.default_modulus;

    auto unify = [&](auto& self, int32_t na_id, int32_t nb_id) -> int32_t {
        const auto& na = a.nodes[static_cast<size_t>(na_id)];
        const auto& nb = b.nodes[static_cast<size_t>(nb_id)];
        bool head_compatible = (na.op == nb.op && na.subop == nb.subop && na.bound_slot == nb.bound_slot);
        bool scalar_compatible = true;
        if (na.op == fn_shared::AstOp::Lit && na.imm != nb.imm) scalar_compatible = false;
        if (head_compatible && scalar_compatible) {
            fn_shared::AstNode out = na;
            if (na.carrier != nb.carrier || na.modulus != nb.modulus) {
                out.carrier = fn_shared::CarrierTag::TypeVar;
                out.modulus = 0u;
                ++res.type_var_count;
            }
            for (int k = 0; k < 4; ++k) {
                if (na.ch[k] >= 0 && nb.ch[k] >= 0) {
                    out.ch[k] = self(self, na.ch[k], nb.ch[k]);
                } else if (na.ch[k] < 0 && nb.ch[k] < 0) {
                    out.ch[k] = -1;
                } else {
                    throw std::runtime_error("Incompatible arity under same opcode");
                }
            }
            return res.schema.add(out);
        }
        // Structural divergence -> emit PatternHole carrying bound subtrees!
        uint8_t hole_slot = static_cast<uint8_t>(fn_shared::kPatternHoleBase + res.hole_count);
        ++res.hole_count;
        res.hole_fillers_a.push_back(detail_au::extract_sub_program(a, na_id));
        res.hole_fillers_b.push_back(detail_au::extract_sub_program(b, nb_id));
        return res.schema.add({
            fn_shared::AstOp::Var, hole_slot, fn_shared::CarrierTag::TypeVar, res.schema.dsl_tier,
            0, -1, 0u, 0, {-1,-1,-1,-1}
        });
    };

    res.schema.root = unify(unify, a.root, b.root);
    return res;
}

inline InstantiatedSchemaResult instantiate_schema(
    const fn_shared::AstProgram& schema,
    const CarrierBindingSpec& spec) {
    InstantiatedSchemaResult out;
    out.concrete_ast.param_argc = schema.param_argc;
    out.concrete_ast.return_arity = schema.return_arity;
    out.concrete_ast.dsl_tier = schema.dsl_tier;
    out.concrete_ast.default_carrier = spec.carrier;
    out.concrete_ast.default_modulus = spec.modulus;

    uint64_t holes_filled = 0u;
    uint64_t vars_bound = 0u;

    auto inst_rec = [&](auto& self, int32_t nid) -> int32_t {
        if (nid < 0) return -1;
        const auto& nd = schema.nodes[static_cast<size_t>(nid)];
        if (nd.op == fn_shared::AstOp::Var && nd.subop >= fn_shared::kPatternHoleBase) {
            size_t hidx = static_cast<size_t>(nd.subop - fn_shared::kPatternHoleBase);
            if (hidx >= spec.hole_fillers.size()) {
                throw std::runtime_error("Missing hole filler during schema instantiation");
            }
            const auto& filler = spec.hole_fillers[hidx];
            ++holes_filled;
            // Inline filler AST recursively with target carrier
            std::map<int32_t, int32_t> fmap;
            auto copy_filler = [&](auto& cf, int32_t fnid) -> int32_t {
                if (fnid < 0) return -1;
                if (fmap.count(fnid)) return fmap[fnid];
                fn_shared::AstNode fnd = filler.nodes[static_cast<size_t>(fnid)];
                if (fnd.carrier == fn_shared::CarrierTag::TypeVar) {
                    fnd.carrier = spec.carrier;
                    fnd.modulus = spec.modulus;
                }
                fnd.carrier = spec.carrier;
                fnd.modulus = spec.modulus;
                for (int k = 0; k < 4; ++k) fnd.ch[k] = cf(cf, fnd.ch[k]);
                int32_t new_id = out.concrete_ast.add(fnd);
                fmap[fnid] = new_id;
                return new_id;
            };
            return copy_filler(copy_filler, filler.root);
        }
        fn_shared::AstNode cnd = nd;
        if (cnd.carrier == fn_shared::CarrierTag::TypeVar) {
            cnd.carrier = spec.carrier;
            cnd.modulus = spec.modulus;
            ++vars_bound;
        }
        for (int k = 0; k < 4; ++k) cnd.ch[k] = self(self, cnd.ch[k]);
        return out.concrete_ast.add(cnd);
    };

    out.concrete_ast.root = inst_rec(inst_rec, schema.root);
    fn_shared::BitWriter bw;
    fn_shared::encode_ast(bw, out.concrete_ast);
    out.adapter_bits = 12u * vars_bound + 24u * holes_filled + 8u;
    out.adapter_ticks = 2u + vars_bound + holes_filled;
    return out;
}

} // namespace fn_tridomain

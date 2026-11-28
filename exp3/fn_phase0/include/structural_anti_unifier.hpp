#pragma once

#include "fn_shared_bridge.hpp"

#include <algorithm>
#include <cstdint>
#include <map>
#include <set>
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

    bool operator==(const CarrierBindingSpec& o) const noexcept = default;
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

inline void encode_carrier_binding_spec(fn_shared::BitWriter& bw, const CarrierBindingSpec& spec) {
    bw.push_uint(static_cast<uint64_t>(spec.carrier), 3);
    bw.push_nat0(spec.modulus);
    bw.push_nat0(spec.hole_fillers.size());
    for (const auto& hf : spec.hole_fillers) {
        fn_shared::encode_ast(bw, hf);
    }
}

inline CarrierBindingSpec decode_carrier_binding_spec(fn_shared::BitReader& br) {
    CarrierBindingSpec spec;
    spec.carrier = static_cast<fn_shared::CarrierTag>(br.read_uint(3));
    spec.modulus = br.read_nat0();
    uint64_t nh = br.read_nat0();
    spec.hole_fillers.resize(static_cast<size_t>(nh));
    for (uint64_t i = 0; i < nh; ++i) {
        spec.hole_fillers[static_cast<size_t>(i)] = fn_shared::decode_ast(br);
    }
    return spec;
}

} // namespace detail_au

inline AntiUnifyResult anti_unify_pair(const fn_shared::AstProgram& a, const fn_shared::AstProgram& b) {
    if (a.root < 0 || b.root < 0) throw std::runtime_error("anti_unify_pair requires valid roots");
    AntiUnifyResult res;
    res.schema.param_argc = std::max(a.param_argc, b.param_argc);
    res.schema.return_arity = std::max(a.return_arity, b.return_arity);
    res.schema.dsl_tier = (a.dsl_tier == fn_shared::DslTier::Memory15 || b.dsl_tier == fn_shared::DslTier::Memory15)
        ? fn_shared::DslTier::Memory15 : fn_shared::DslTier::Core11;
    res.schema.default_carrier = (a.default_carrier == b.default_carrier && a.default_modulus == b.default_modulus)
        ? a.default_carrier : fn_shared::CarrierTag::TypeVar;
    res.schema.default_modulus = (res.schema.default_carrier == fn_shared::CarrierTag::TypeVar) ? 0u : a.default_modulus;

    // Precompute subtree SHA-256 hashes for true Plotkin LGG memoization across repeated disagreement pairs
    std::vector<std::string> sub_sha_a(a.nodes.size());
    std::vector<std::string> sub_sha_b(b.nodes.size());
    for (size_t i = 0; i < a.nodes.size(); ++i) {
        sub_sha_a[i] = fn_shared::canonical_ast_sha256(detail_au::extract_sub_program(a, static_cast<int32_t>(i)));
    }
    for (size_t i = 0; i < b.nodes.size(); ++i) {
        sub_sha_b[i] = fn_shared::canonical_ast_sha256(detail_au::extract_sub_program(b, static_cast<int32_t>(i)));
    }

    std::map<std::pair<std::string, std::string>, uint8_t> memo_holes;
    uint32_t tv_cnt = 0u;

    auto unify = [&](auto& self, int32_t na_id, int32_t nb_id) -> int32_t {
        const auto& na = a.nodes[static_cast<size_t>(na_id)];
        const auto& nb = b.nodes[static_cast<size_t>(nb_id)];
        bool children_shape_match = true;
        for (int k = 0; k < 4; ++k) {
            if ((na.ch[static_cast<size_t>(k)] >= 0) != (nb.ch[static_cast<size_t>(k)] >= 0)) {
                children_shape_match = false;
                break;
            }
        }
        bool semantic_compatible =
            (na.op == nb.op) &&
            (na.subop == nb.subop) &&
            (na.node_tier == nb.node_tier) &&
            (na.bound_slot == nb.bound_slot) &&
            (na.region == nb.region) &&
            (na.imm == nb.imm) &&
            children_shape_match;

        if (semantic_compatible) {
            fn_shared::AstNode out = na;
            if (na.carrier != nb.carrier || na.modulus != nb.modulus) {
                out.carrier = fn_shared::CarrierTag::TypeVar;
                out.modulus = 0u;
                ++tv_cnt;
            }
            for (int k = 0; k < 4; ++k) {
                if (na.ch[static_cast<size_t>(k)] >= 0) {
                    out.ch[static_cast<size_t>(k)] = self(self, na.ch[static_cast<size_t>(k)], nb.ch[static_cast<size_t>(k)]);
                } else {
                    out.ch[static_cast<size_t>(k)] = -1;
                }
            }
            return res.schema.add(out);
        }

        // Structural or semantic divergence (including CallOrgan imm, tier, region, Lit) -> Plotkin LGG hole!
        std::pair<std::string, std::string> key{
            sub_sha_a[static_cast<size_t>(na_id)],
            sub_sha_b[static_cast<size_t>(nb_id)]
        };
        uint8_t hole_slot = 0u;
        auto mit = memo_holes.find(key);
        if (mit != memo_holes.end()) {
            hole_slot = mit->second;
        } else {
            hole_slot = static_cast<uint8_t>(fn_shared::kPatternHoleBase + res.hole_count);
            memo_holes[key] = hole_slot;
            ++res.hole_count;
            res.hole_fillers_a.push_back(detail_au::extract_sub_program(a, na_id));
            res.hole_fillers_b.push_back(detail_au::extract_sub_program(b, nb_id));
        }
        ++tv_cnt;
        return res.schema.add({
            fn_shared::AstOp::Var, hole_slot, fn_shared::CarrierTag::TypeVar, res.schema.dsl_tier,
            0, -1, 0u, 0, {-1,-1,-1,-1}
        });
    };

    res.schema.root = unify(unify, a.root, b.root);
    res.type_var_count = tv_cnt;
    return res;
}

inline InstantiatedSchemaResult instantiate_schema(
    const fn_shared::AstProgram& schema,
    const CarrierBindingSpec& spec) {
    if (schema.root < 0 || schema.nodes.empty()) {
        throw std::runtime_error("instantiate_schema requires valid schema AST");
    }
    if (spec.carrier == fn_shared::CarrierTag::TypeVar) {
        throw std::runtime_error("instantiate_schema rejects unresolved TypeVar target carrier");
    }
    if (spec.carrier == fn_shared::CarrierTag::ModM && spec.modulus == 0u) {
        throw std::runtime_error("instantiate_schema requires nonzero modulus for ModM target carrier");
    }

    // P1-05: Collect exact pattern hole indices in schema and enforce exact contiguous filler count & soundness
    std::set<size_t> used_holes;
    for (const auto& nd : schema.nodes) {
        if (nd.op == fn_shared::AstOp::Var && nd.subop >= fn_shared::kPatternHoleBase) {
            used_holes.insert(static_cast<size_t>(nd.subop - fn_shared::kPatternHoleBase));
        }
    }
    if (!used_holes.empty()) {
        size_t max_h = *used_holes.rbegin();
        if (max_h + 1u != used_holes.size()) {
            throw std::runtime_error("Schema pattern hole indices are non-contiguous");
        }
    }
    if (spec.hole_fillers.size() != used_holes.size()) {
        throw std::runtime_error("Hole filler count mismatch (expected=" + std::to_string(used_holes.size()) +
                                 ", got=" + std::to_string(spec.hole_fillers.size()) + ")");
    }
    for (size_t hi = 0u; hi < spec.hole_fillers.size(); ++hi) {
        const auto& f = spec.hole_fillers[hi];
        if (f.root < 0 || f.nodes.empty()) {
            throw std::runtime_error("Empty/invalid filler AST at hole " + std::to_string(hi));
        }
        if (static_cast<uint8_t>(f.dsl_tier) > static_cast<uint8_t>(schema.dsl_tier)) {
            throw std::runtime_error("Filler DSL tier exceeds schema tier at hole " + std::to_string(hi));
        }
        if (f.default_carrier != spec.carrier) {
            throw std::runtime_error("Filler carrier mismatch against binding spec at hole " + std::to_string(hi));
        }
        if (spec.carrier == fn_shared::CarrierTag::ModM && f.default_modulus != spec.modulus) {
            throw std::runtime_error("Filler modulus mismatch against ModM binding spec at hole " + std::to_string(hi));
        }
        for (const auto& fnd : f.nodes) {
            if (fnd.carrier == fn_shared::CarrierTag::TypeVar || fnd.carrier != spec.carrier) {
                throw std::runtime_error("Filler contains TypeVar or mismatched node carrier at hole " + std::to_string(hi));
            }
            if (spec.carrier == fn_shared::CarrierTag::ModM && fnd.modulus != 0u && fnd.modulus != spec.modulus) {
                throw std::runtime_error("Filler contains mismatched ModM node modulus at hole " + std::to_string(hi));
            }
            if (fnd.op == fn_shared::AstOp::Var && fnd.subop >= fn_shared::kPatternHoleBase) {
                throw std::runtime_error("Filler contains nested unresolved pattern hole at hole " + std::to_string(hi));
            }
        }
    }

    InstantiatedSchemaResult out;
    out.concrete_ast.param_argc = schema.param_argc;
    out.concrete_ast.return_arity = schema.return_arity;
    out.concrete_ast.dsl_tier = schema.dsl_tier;
    out.concrete_ast.default_carrier = spec.carrier;
    out.concrete_ast.default_modulus = spec.modulus;

    uint64_t traversal_steps = 0u;

    auto inst_rec = [&](auto& self, int32_t nid) -> int32_t {
        if (nid < 0) return -1;
        ++traversal_steps;
        const auto& nd = schema.nodes[static_cast<size_t>(nid)];
        if (nd.op == fn_shared::AstOp::Var && nd.subop >= fn_shared::kPatternHoleBase) {
            size_t hidx = static_cast<size_t>(nd.subop - fn_shared::kPatternHoleBase);
            if (hidx >= spec.hole_fillers.size()) {
                throw std::runtime_error("Missing hole filler during schema instantiation");
            }
            const auto& filler = spec.hole_fillers[hidx];
            std::map<int32_t, int32_t> fmap;
            auto copy_filler = [&](auto& cf, int32_t fnid) -> int32_t {
                if (fnid < 0) return -1;
                if (fmap.count(fnid)) return fmap[fnid];
                ++traversal_steps;
                fn_shared::AstNode fnd = filler.nodes[static_cast<size_t>(fnid)];
                if (fnd.modulus == 0u && spec.modulus != 0u) fnd.modulus = spec.modulus;
                for (int k = 0; k < 4; ++k) fnd.ch[static_cast<size_t>(k)] = cf(cf, fnd.ch[static_cast<size_t>(k)]);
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
        }
        for (int k = 0; k < 4; ++k) cnd.ch[static_cast<size_t>(k)] = self(self, cnd.ch[static_cast<size_t>(k)]);
        return out.concrete_ast.add(cnd);
    };

    out.concrete_ast.root = inst_rec(inst_rec, schema.root);
    for (const auto& nd : out.concrete_ast.nodes) {
        if (nd.carrier == fn_shared::CarrierTag::TypeVar ||
            (nd.op == fn_shared::AstOp::Var && nd.subop >= fn_shared::kPatternHoleBase)) {
            throw std::runtime_error("Instantiated concrete AST still contains unresolved TypeVar or hole");
        }
    }

    // P1-04: Real Kraft bit cost measured from CarrierBindingSpec BitWriter serialization + full operator== roundtrip
    fn_shared::BitWriter bw;
    detail_au::encode_carrier_binding_spec(bw, spec);
    out.adapter_bits = bw.bits.size();
    {
        fn_shared::BitReader br(bw.bits);
        CarrierBindingSpec rt = detail_au::decode_carrier_binding_spec(br);
        if (br.pos != bw.bits.size() || !(rt == spec)) {
            throw std::runtime_error("CarrierBindingSpec Kraft deep roundtrip mismatch");
        }
    }
    out.adapter_ticks = traversal_steps;
    return out;
}

} // namespace fn_tridomain

// Standalone OS-Process-Isolated Blind Transfer Learner (NO origin vault header/link/read access)
#include "../include/blind_learner_bank.hpp"
#include "../include/structural_anti_unifier.hpp"

#include <cerrno>
#include <fcntl.h>
#include <filesystem>
#include <iostream>
#include <sstream>
#include <string>
#include <unistd.h>
#include <vector>

using namespace fn_shared;
using namespace fn_tridomain;

namespace {

struct TaskPair {
    int64_t x0{0};
    int64_t x1{0};
    uint64_t y0{0};
    uint64_t y1{0};
};

struct ArmOutcome {
    std::string mode{};
    uint32_t train_hits{0};
    uint32_t train_total{0};
    int test_passed{0};
    int test_total{0};
    uint32_t budget_used{0};
    uint32_t budget_limit{0};
    uint64_t train_ticks{0};
    uint64_t test_ticks{0};
    uint64_t adapter_bits{0};
    uint64_t adapter_ticks{0};
    bool verified_test_pass{false};
};

AstProgram make_lit(int64_t v, CarrierTag car, uint64_t mod) {
    AstProgram p; p.param_argc = 2; p.return_arity = 1; p.default_carrier = car; p.default_modulus = mod;
    p.root = p.add({AstOp::Lit, 0, car, DslTier::Core11, 0, -1, mod, v, {-1,-1,-1,-1}});
    return p;
}

AstProgram rebind_carrier(const AstProgram& src, CarrierTag car, uint64_t mod) {
    AstProgram out = src;
    out.default_carrier = car;
    out.default_modulus = mod;
    for (auto& nd : out.nodes) {
        nd.carrier = car;
        nd.modulus = mod;
    }
    return out;
}

AstProgram make_sham_schema() {
    AstProgram s;
    s.param_argc = 2; s.return_arity = 2; s.default_carrier = CarrierTag::TypeVar;
    int32_t x0 = s.add({AstOp::Var, 0, CarrierTag::TypeVar, DslTier::Core11, 0, -1, 0u, 0, {-1,-1,-1,-1}});
    int32_t x1 = s.add({AstOp::Var, 1, CarrierTag::TypeVar, DslTier::Core11, 0, -1, 0u, 0, {-1,-1,-1,-1}});
    int32_t h0 = s.add({AstOp::Var, kPatternHoleBase, CarrierTag::TypeVar, DslTier::Core11, 0, -1, 0u, 0, {-1,-1,-1,-1}});
    int32_t h1 = s.add({AstOp::Var, static_cast<uint8_t>(kPatternHoleBase + 1u), CarrierTag::TypeVar, DslTier::Core11, 0, -1, 0u, 0, {-1,-1,-1,-1}});
    int32_t c0 = s.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), CarrierTag::TypeVar, DslTier::Core11, 0, -1, 0u, 0, {x0, h0, -1, -1}});
    int32_t c1 = s.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Mul), CarrierTag::TypeVar, DslTier::Core11, 0, -1, 0u, 0, {x1, h1, -1, -1}});
    s.root = s.add({AstOp::Tuple, 2, CarrierTag::TypeVar, DslTier::Core11, 0, -1, 0u, 0, {c0, c1, -1, -1}});
    return s;
}

struct EvalScore {
    int hits{0};
    uint64_t ticks{0};
};

EvalScore eval_tuple2(const AstProgram& prog, const std::vector<TaskPair>& pairs, uint64_t mod) {
    EvalScore es;
    for (const auto& tp : pairs) {
        auto vr = eval_ast(prog, {RuntimeVal::make_mod(tp.x0, mod), RuntimeVal::make_mod(tp.x1, mod)});
        es.ticks += vr.ticks;
        if (vr.status == ExecStatus::Ok && vr.val.arity == 2u &&
            static_cast<uint64_t>(vr.val.lanes[0]) == tp.y0 &&
            static_cast<uint64_t>(vr.val.lanes[1]) == tp.y1) {
            ++es.hits;
        }
    }
    return es;
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 5) {
        std::cerr << "Usage: run_blind_transfer_learner <blind_bank.bin> <task_io.txt> <locked_probe_path> <out_json>\n";
        return 2;
    }
    std::filesystem::path bank_path(argv[1]);
    std::filesystem::path task_path(argv[2]);
    const char* locked_probe = argv[3];
    std::filesystem::path out_json(argv[4]);

    // 1. Live OS-level permission isolation check: MUST fail with EACCES!
    errno = 0;
    int probe_fd = ::open(locked_probe, O_RDONLY);
    int probe_errno = errno;
    if (probe_fd >= 0) {
        ::close(probe_fd);
        std::cerr << "[FAIL] Blind learner unexpectedly gained read access to isolated probe path!\n";
        return 3;
    }
    if (probe_errno != EACCES) {
        std::cerr << "[FAIL] Expected EACCES probing isolated path, got errno=" << probe_errno << "\n";
        return 4;
    }

    BlindLearnerBank bank = BlindLearnerBank::load_blind_bank(bank_path);

    uint64_t target_mod = 0u;
    uint32_t budget_B = 300u;
    std::vector<TaskPair> train_pairs;
    std::vector<TaskPair> test_pairs;
    {
        std::istringstream iss(read_text_file(task_path));
        std::string tag;
        while (iss >> tag) {
            if (tag == "MOD") { iss >> target_mod; }
            else if (tag == "BUDGET") { iss >> budget_B; }
            else if (tag == "TRAIN") {
                TaskPair tp; iss >> tp.x0 >> tp.x1 >> tp.y0 >> tp.y1;
                train_pairs.push_back(tp);
            } else if (tag == "TEST") {
                TaskPair tp; iss >> tp.x0 >> tp.x1 >> tp.y0 >> tp.y1;
                test_pairs.push_back(tp);
            }
        }
    }
    if (target_mod == 0u || train_pairs.empty() || test_pairs.empty()) {
        std::cerr << "[FAIL] Invalid task_io specification\n";
        return 5;
    }

    std::vector<ArmOutcome> arms;

    // 1. NoTransfer: generic Tuple2 Core11 search from scratch up to budget B
    {
        ArmOutcome arm{"NoTransfer", 0, static_cast<uint32_t>(train_pairs.size()), 0, static_cast<int>(test_pairs.size()), 0, budget_B};
        AstProgram best = make_lit(0, CarrierTag::ModM, target_mod);
        int best_hits = -1;
        const AluOp ops[3]{AluOp::Add, AluOp::Sub, AluOp::Mul};
        for (int oi = 0; oi < 3 && arm.budget_used < budget_B; ++oi) {
            for (int64_t c0 = 0; c0 <= 16 && arm.budget_used < budget_B; ++c0) {
                for (int64_t c1 = 0; c1 <= 16 && arm.budget_used < budget_B; ++c1) {
                    AstProgram cand;
                    cand.param_argc = 2; cand.return_arity = 2;
                    cand.default_carrier = CarrierTag::ModM; cand.default_modulus = target_mod;
                    int32_t x0 = cand.add({AstOp::Var, 0, CarrierTag::ModM, DslTier::Core11, 0, -1, target_mod, 0, {-1,-1,-1,-1}});
                    int32_t x1 = cand.add({AstOp::Var, 1, CarrierTag::ModM, DslTier::Core11, 0, -1, target_mod, 0, {-1,-1,-1,-1}});
                    int32_t l0 = cand.add({AstOp::Lit, 0, CarrierTag::ModM, DslTier::Core11, 0, -1, target_mod, c0, {-1,-1,-1,-1}});
                    int32_t l1 = cand.add({AstOp::Lit, 0, CarrierTag::ModM, DslTier::Core11, 0, -1, target_mod, c1, {-1,-1,-1,-1}});
                    int32_t r0 = cand.add({AstOp::Alu2, static_cast<uint8_t>(ops[oi]), CarrierTag::ModM, DslTier::Core11, 0, -1, target_mod, 0, {x0, l0, -1, -1}});
                    int32_t r1 = cand.add({AstOp::Alu2, static_cast<uint8_t>(ops[oi]), CarrierTag::ModM, DslTier::Core11, 0, -1, target_mod, 0, {x1, l1, -1, -1}});
                    cand.root = cand.add({AstOp::Tuple, 2, CarrierTag::ModM, DslTier::Core11, 0, -1, target_mod, 0, {r0, r1, -1, -1}});
                    EvalScore sc = eval_tuple2(cand, train_pairs, target_mod);
                    arm.train_ticks += sc.ticks;
                    ++arm.budget_used;
                    if (sc.hits > best_hits) { best_hits = sc.hits; best = cand; }
                }
            }
        }
        arm.train_hits = static_cast<uint32_t>(std::max(0, best_hits));
        EvalScore ts = eval_tuple2(best, test_pairs, target_mod);
        arm.test_passed = ts.hits; arm.test_ticks = ts.ticks;
        arm.verified_test_pass = (arm.test_passed == arm.test_total);
        arms.push_back(arm);
    }

    // 2. RandomTransfer: SplitMix64 random organ draw from bank + constant mutation up to budget B
    {
        ArmOutcome arm{"RandomTransfer", 0, static_cast<uint32_t>(train_pairs.size()), 0, static_cast<int>(test_pairs.size()), 0, budget_B};
        uint64_t rng = 0x517CC1B727220A95ULL;
        size_t pick = static_cast<size_t>(splitmix64_next(rng) % bank.blind_view().size());
        AstProgram base = rebind_carrier(bank.blind_view()[pick].ast, CarrierTag::ModM, target_mod);
        AstProgram best = base;
        int best_hits = -1;
        std::vector<size_t> lit_nodes;
        for (size_t i = 0; i < base.nodes.size(); ++i) {
            if (base.nodes[i].op == AstOp::Lit) lit_nodes.push_back(i);
        }
        while (arm.budget_used < budget_B) {
            AstProgram cand = base;
            for (size_t ln : lit_nodes) {
                cand.nodes[ln].imm = static_cast<int64_t>(splitmix64_next(rng) % 17ULL);
            }
            EvalScore sc = eval_tuple2(cand, train_pairs, target_mod);
            arm.train_ticks += sc.ticks;
            ++arm.budget_used;
            if (sc.hits > best_hits) { best_hits = sc.hits; best = cand; }
            if (best_hits == static_cast<int>(train_pairs.size())) break;
        }
        arm.train_hits = static_cast<uint32_t>(std::max(0, best_hits));
        EvalScore ts = eval_tuple2(best, test_pairs, target_mod);
        arm.test_passed = ts.hits; arm.test_ticks = ts.ticks;
        arm.verified_test_pass = (arm.test_passed == arm.test_total);
        arms.push_back(arm);
    }

    // 3. ShamTransfer: wrong algebraic structure schema (Add, Mul) searched over [0..16]^2 <= 300
    {
        ArmOutcome arm{"ShamTransfer", 0, static_cast<uint32_t>(train_pairs.size()), 0, static_cast<int>(test_pairs.size()), 0, budget_B};
        AstProgram sham_schema = make_sham_schema();
        AstProgram best = make_lit(0, CarrierTag::ModM, target_mod);
        int best_hits = -1;
        for (int64_t c0 = 0; c0 <= 16 && arm.budget_used < budget_B; ++c0) {
            for (int64_t c1 = 0; c1 <= 16 && arm.budget_used < budget_B; ++c1) {
                CarrierBindingSpec sp{CarrierTag::ModM, target_mod, {
                    make_lit(c0, CarrierTag::ModM, target_mod),
                    make_lit(c1, CarrierTag::ModM, target_mod)
                }};
                InstantiatedSchemaResult ir = instantiate_schema(sham_schema, sp);
                EvalScore sc = eval_tuple2(ir.concrete_ast, train_pairs, target_mod);
                arm.train_ticks += sc.ticks + ir.adapter_ticks;
                ++arm.budget_used;
                if (sc.hits > best_hits) {
                    best_hits = sc.hits; best = ir.concrete_ast;
                    arm.adapter_bits = ir.adapter_bits; arm.adapter_ticks = ir.adapter_ticks;
                }
            }
        }
        arm.train_hits = static_cast<uint32_t>(std::max(0, best_hits));
        EvalScore ts = eval_tuple2(best, test_pairs, target_mod);
        arm.test_passed = ts.hits; arm.test_ticks = ts.ticks;
        arm.verified_test_pass = (arm.test_passed == arm.test_total);
        arms.push_back(arm);
    }

    // 4. AutoSelect_L2: selects best single concrete organ handle from blind_view() + adapts independent leaves within SAME budget B=300
    // Because single source organs lack the cross-domain tied Plotkin LGG hole parameter, 3 concrete Lit leaves require 17^3=4913 > 300!
    {
        ArmOutcome arm{"AutoSelect_L2", 0, static_cast<uint32_t>(train_pairs.size()), 0, static_cast<int>(test_pairs.size()), 0, budget_B};
        AstProgram best = make_lit(0, CarrierTag::ModM, target_mod);
        int best_hits = -1;
        size_t best_idx = 0;
        for (size_t i = 0; i < bank.blind_view().size() && arm.budget_used < budget_B; ++i) {
            const auto& h = bank.blind_view()[i];
            if (h.param_argc != 2 || h.return_arity != 2) continue;
            AstProgram cand = rebind_carrier(h.ast, CarrierTag::ModM, target_mod);
            EvalScore sc = eval_tuple2(cand, train_pairs, target_mod);
            arm.train_ticks += sc.ticks;
            ++arm.budget_used;
            if (sc.hits > best_hits || (sc.hits == best_hits && cand.nodes.size() > best.nodes.size())) {
                best_hits = sc.hits; best = cand; best_idx = i;
            }
        }
        AstProgram chosen = rebind_carrier(bank.blind_view()[best_idx].ast, CarrierTag::ModM, target_mod);
        std::vector<size_t> lit_nodes;
        for (size_t i = 0; i < chosen.nodes.size(); ++i) {
            if (chosen.nodes[i].op == AstOp::Lit) lit_nodes.push_back(i);
        }
        // Try uniform diagonal first (17 evals), then 3D tuple scan until budget B is exhausted
        for (int64_t d = 0; d <= 16 && arm.budget_used < budget_B; ++d) {
            AstProgram cand = chosen;
            for (size_t ln : lit_nodes) cand.nodes[ln].imm = d;
            EvalScore sc = eval_tuple2(cand, train_pairs, target_mod);
            arm.train_ticks += sc.ticks;
            ++arm.budget_used;
            if (sc.hits > best_hits) { best_hits = sc.hits; best = cand; }
        }
        if (lit_nodes.size() >= 3u) {
            for (int64_t c0 = 0; c0 <= 16 && arm.budget_used < budget_B; ++c0) {
                for (int64_t c1 = 0; c1 <= 16 && arm.budget_used < budget_B; ++c1) {
                    for (int64_t c2 = 0; c2 <= 16 && arm.budget_used < budget_B; ++c2) {
                        AstProgram cand = chosen;
                        cand.nodes[lit_nodes[0]].imm = c0;
                        cand.nodes[lit_nodes[1]].imm = c1;
                        cand.nodes[lit_nodes[2]].imm = c2;
                        EvalScore sc = eval_tuple2(cand, train_pairs, target_mod);
                        arm.train_ticks += sc.ticks;
                        ++arm.budget_used;
                        if (sc.hits > best_hits) { best_hits = sc.hits; best = cand; }
                    }
                }
            }
        }
        arm.train_hits = static_cast<uint32_t>(std::max(0, best_hits));
        EvalScore ts = eval_tuple2(best, test_pairs, target_mod);
        arm.test_passed = ts.hits; arm.test_ticks = ts.ticks;
        arm.verified_test_pass = (arm.test_passed == arm.test_total);
        arms.push_back(arm);
    }

    // 5. AutoMerge_L3: runs structural Plotkin LGG anti-unifier over compatible blind handles -> 2 tied holes -> 17^2 = 289 <= 300!
    {
        ArmOutcome arm{"AutoMerge_L3", 0, static_cast<uint32_t>(train_pairs.size()), 0, static_cast<int>(test_pairs.size()), 0, budget_B};
        AntiUnifyResult best_au;
        bool found_schema = false;
        const auto& view = bank.blind_view();
        for (size_t i = 0; i < view.size() && !found_schema; ++i) {
            for (size_t j = i + 1; j < view.size() && !found_schema; ++j) {
                if (view[i].param_argc != 2 || view[j].param_argc != 2 ||
                    view[i].return_arity != 2 || view[j].return_arity != 2) continue;
                AntiUnifyResult au = anti_unify_pair(view[i].ast, view[j].ast);
                if (au.type_var_count > 0u && au.hole_count == 2u) {
                    best_au = std::move(au);
                    found_schema = true;
                }
            }
        }
        AstProgram best = make_lit(0, CarrierTag::ModM, target_mod);
        int best_hits = -1;
        if (found_schema) {
            for (int64_t c0 = 0; c0 <= 16 && arm.budget_used < budget_B; ++c0) {
                for (int64_t c1 = 0; c1 <= 16 && arm.budget_used < budget_B; ++c1) {
                    CarrierBindingSpec sp{CarrierTag::ModM, target_mod, {
                        make_lit(c0, CarrierTag::ModM, target_mod),
                        make_lit(c1, CarrierTag::ModM, target_mod)
                    }};
                    InstantiatedSchemaResult ir = instantiate_schema(best_au.schema, sp);
                    EvalScore sc = eval_tuple2(ir.concrete_ast, train_pairs, target_mod);
                    arm.train_ticks += sc.ticks + ir.adapter_ticks;
                    ++arm.budget_used;
                    if (sc.hits > best_hits) {
                        best_hits = sc.hits;
                        best = ir.concrete_ast;
                        arm.adapter_bits = ir.adapter_bits;
                        arm.adapter_ticks = ir.adapter_ticks;
                    }
                    if (best_hits == static_cast<int>(train_pairs.size())) break;
                }
                if (best_hits == static_cast<int>(train_pairs.size())) break;
            }
        }
        arm.train_hits = static_cast<uint32_t>(std::max(0, best_hits));
        EvalScore ts = eval_tuple2(best, test_pairs, target_mod);
        arm.test_passed = ts.hits; arm.test_ticks = ts.ticks;
        arm.verified_test_pass = (arm.test_passed == arm.test_total);
        arms.push_back(arm);
    }

    std::ostringstream os;
    os << "{\n  \"vault_isolation_eacces_verified\": true,\n"
       << "  \"vault_probe_errno\": " << probe_errno << ",\n"
       << "  \"target_modulus\": " << target_mod << ",\n"
       << "  \"equal_train_samples\": " << train_pairs.size() << ",\n"
       << "  \"equal_eval_budget_B\": " << budget_B << ",\n"
       << "  \"heldout_test_samples\": " << test_pairs.size() << ",\n"
       << "  \"arms\": [\n";
    for (size_t i = 0; i < arms.size(); ++i) {
        const auto& a = arms[i];
        os << "    {\"mode\": \"" << a.mode
           << "\", \"train_hits\": " << a.train_hits
           << ", \"train_total\": " << a.train_total
           << ", \"test_passed\": " << a.test_passed
           << ", \"test_total\": " << a.test_total
           << ", \"budget_used\": " << a.budget_used
           << ", \"budget_limit\": " << a.budget_limit
           << ", \"train_ticks\": " << a.train_ticks
           << ", \"test_ticks\": " << a.test_ticks
           << ", \"adapter_bits\": " << a.adapter_bits
           << ", \"adapter_ticks\": " << a.adapter_ticks
           << ", \"verified\": " << (a.verified_test_pass ? "true" : "false") << "}"
           << (i + 1 < arms.size() ? "," : "") << "\n";
    }
    os << "  ]\n}\n";
    write_text_file(out_json, os.str());
    return 0;
}

#pragma once

#include "../../../shared_kernel/include/fn_shared/unified_ast_vm.hpp"
#include "../../../shared_kernel/include/fn_shared/sha256_util.hpp"
#include "../../../shared_kernel/include/fn_shared/native_cpp_codegen.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <deque>
#include <dlfcn.h>
#include <filesystem>
#include <fstream>
#include <functional>
#include <limits>
#include <map>
#include <sstream>
#include <string>
#include <unistd.h>
#include <utility>
#include <vector>

namespace fn_exp4 {

inline constexpr uint32_t kNMetaMax = 24u;
inline constexpr uint32_t kNTaskMax = 64u;
inline constexpr uint32_t kMaxHandlesPerCall = 4096u;
inline constexpr uint64_t kDefaultBTaskTicks = 2000000ULL;
inline constexpr uint32_t kDefaultBTaskProbes = 64u;
inline constexpr uint32_t kDefaultBTaskLean = 16u;
inline constexpr double   kDefaultTWallMaxSec = 5.0;
inline constexpr uint64_t kDefaultBAuxTicks = 3000000ULL;
inline constexpr double   kDefaultBAuxCpuSec = 15.0;

inline uint64_t read_thread_cpu_ns() noexcept {
    struct timespec ts{};
    if (::clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts) == 0) {
        return static_cast<uint64_t>(ts.tv_sec) * 1000000000ULL +
               static_cast<uint64_t>(ts.tv_nsec);
    }
    return 0ULL;
}

inline uint64_t read_monotonic_wall_ns() noexcept {
    return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count());
}

enum class MetaOp : uint8_t {
    QueryEnv     = 20,
    AstInspect   = 21,
    AstConstruct = 22,
    AstSplice    = 23,
    EvalAst      = 24,
    AntiUnifyRaw = 25,
};

inline bool is_meta_op(uint8_t op_u8) noexcept {
    return op_u8 >= 20u && op_u8 <= 25u;
}

enum class ProgKind : uint8_t {
    TaskProg    = 0,
    LearnerProg = 1,
};

enum class OutPortKind : uint8_t {
    PriorityScore       = 0,
    PruneDecision       = 1,
    CandidateAst        = 2,
    QuotientHypothesis  = 3,
    DownstreamBus       = 4,
};

inline const char* out_port_name(OutPortKind k) noexcept {
    switch (k) {
        case OutPortKind::PriorityScore: return "Out_PriorityScore";
        case OutPortKind::PruneDecision: return "Out_PruneDecision";
        case OutPortKind::CandidateAst: return "Out_CandidateAst";
        case OutPortKind::QuotientHypothesis: return "Out_QuotientHypothesis";
        case OutPortKind::DownstreamBus: return "Out_DownstreamBus";
    }
    return "Out_DownstreamBus";
}

enum InPortMask : uint32_t {
    kInEnvQueryCap          = 1u << 0,
    kInCandidateAst         = 1u << 1,
    kInTaskCounterexamples  = 1u << 2,
    kInFrontierStats        = 1u << 3,
    kInUpstreamBus          = 1u << 4,
};

enum class CallGraphPolicy : uint8_t {
    FrozenAcyclicDAG   = 0, // Experimental safety constraint preventing cyclic non-termination
    FuelBoundedGeneral = 1, // General fuel-bounded recursive invocation
};

struct DualLedgerMeter {
    // Deterministic algorithmic ledger (L_alg)
    uint64_t vm_ticks{0};
    uint64_t ast_meta_ops{0};
    uint64_t candidates_evaluated{0};
    uint64_t env_probes{0};
    uint64_t lean_calls{0};
    uint64_t nodes_copied_or_checked{0};
    // Distinct physical hardware ledger (L_phys: CLOCK_THREAD_CPUTIME_ID != steady_clock wall_ns)
    uint64_t cpu_time_ns{0};
    uint64_t wall_clock_ns{0};
    uint64_t peak_rss_kb{0};
    uint64_t prover_wall_ns{0};
    uint64_t observer_cpu_ns{0};

    bool operator==(const DualLedgerMeter& o) const noexcept = default;
};

// Multi-frame reference-shared FuelStack with mid-execution CPU & wall-clock hard cutoff:
// Every spend(k) deducts k from EVERY active caller/parent/grandparent/root frame AND checks physical deadlines.
struct FuelStack {
    std::vector<uint64_t> frames{};
    uint64_t total_spent{0};
    uint64_t cpu_deadline_ns{std::numeric_limits<uint64_t>::max()};
    uint64_t wall_deadline_ns{std::numeric_limits<uint64_t>::max()};
    bool exhausted{false};
    bool physical_timeout{false};

    explicit FuelStack(
        uint64_t root_cap = kDefaultBTaskTicks,
        uint64_t cpu_budget_ns = 0ULL,
        uint64_t wall_budget_ns = 0ULL) {
        frames.push_back(root_cap);
        if (cpu_budget_ns > 0ULL) cpu_deadline_ns = read_thread_cpu_ns() + cpu_budget_ns;
        if (wall_budget_ns > 0ULL) wall_deadline_ns = read_monotonic_wall_ns() + wall_budget_ns;
    }

    bool check_physical_deadlines() noexcept {
        if (cpu_deadline_ns != std::numeric_limits<uint64_t>::max()) {
            if (read_thread_cpu_ns() >= cpu_deadline_ns) {
                physical_timeout = true;
                exhausted = true;
                return false;
            }
        }
        if (wall_deadline_ns != std::numeric_limits<uint64_t>::max()) {
            if (read_monotonic_wall_ns() >= wall_deadline_ns) {
                physical_timeout = true;
                exhausted = true;
                return false;
            }
        }
        return true;
    }

    bool can_spend(uint64_t k) const noexcept {
        if (exhausted) return false;
        for (uint64_t f : frames) {
            if (f < k) return false;
        }
        return true;
    }

    bool spend(uint64_t k, DualLedgerMeter* meter = nullptr) noexcept {
        if (!can_spend(k)) {
            exhausted = true;
            return false;
        }
        uint64_t prev_bucket = total_spent >> 6u;
        for (uint64_t& f : frames) f -= k;
        total_spent += k;
        if (meter) meter->vm_ticks += k;
        if ((total_spent >> 6u) != prev_bucket || k >= 64u) {
            if (!check_physical_deadlines()) return false;
        }
        return true;
    }

    uint64_t min_remaining() const noexcept {
        if (exhausted || frames.empty()) return 0;
        uint64_t m = frames[0];
        for (uint64_t f : frames) m = std::min(m, f);
        return m;
    }

    bool push_frame(uint64_t req_cap) {
        if (exhausted) return false;
        uint64_t parent_rem = frames.empty() ? req_cap : frames.back();
        frames.push_back(std::min(req_cap, parent_rem));
        return true;
    }

    void pop_frame() noexcept {
        if (frames.size() > 1u) frames.pop_back();
    }
};

struct MetaNode {
    uint8_t op{0};      // 0..14 (AstOp) or 20..25 (MetaOp)
    uint8_t subop{0};
    fn_shared::CarrierTag carrier{fn_shared::CarrierTag::Int128};
    int8_t bound_slot{-1};
    uint64_t modulus{0};
    int64_t imm_i64{0};
    std::array<int32_t, 4> ch{-1, -1, -1, -1};
    uint32_t subtree_size{1};

    bool operator==(const MetaNode& o) const noexcept = default;
};

struct ProgHeader {
    ProgKind prog_kind{ProgKind::TaskProg};
    uint32_t in_port_mask{0};
    OutPortKind out_port_kind{OutPortKind::CandidateAst};
    uint8_t param_argc{1};
    uint8_t return_arity{1};
    fn_shared::DslTier dsl_tier{fn_shared::DslTier::Core11};
    fn_shared::CarrierTag default_carrier{fn_shared::CarrierTag::Int128};
    uint64_t default_modulus{0};
    uint32_t node_count{0};
    int32_t root_idx{-1};

    bool operator==(const ProgHeader& o) const noexcept = default;
};

struct ProgObj {
    ProgHeader header{};
    std::vector<MetaNode> nodes{};

    int32_t add_node(const MetaNode& n) {
        int32_t id = static_cast<int32_t>(nodes.size());
        nodes.push_back(n);
        header.node_count = static_cast<uint32_t>(nodes.size());
        return id;
    }

    bool operator==(const ProgObj& o) const noexcept = default;
};

struct ProgOrganSlot {
    uint32_t organ_id{0};
    ProgObj ast{};

    bool operator==(const ProgOrganSlot& o) const noexcept = default;
};

using TaintSet = std::vector<uint32_t>;

inline TaintSet taint_union(const TaintSet& a, const TaintSet& b) {
    if (a.empty()) return b;
    if (b.empty()) return a;
    TaintSet out;
    out.reserve(a.size() + b.size());
    std::set_union(a.begin(), a.end(), b.begin(), b.end(), std::back_inserter(out));
    return out;
}

inline TaintSet taint_singleton(uint32_t oid) {
    if (oid == 0u) return {};
    return TaintSet{oid};
}

// ---------------------------------------------------------------------------
// Exact Canonical Prefix-Free Kraft Encoder/Decoder for ProgObj
// Bit-for-bit aligned with kraft_meta_prefix_free_proof.lean
// ---------------------------------------------------------------------------
inline std::vector<uint8_t> encode_progobj_kraft_bits(const ProgObj& p) {
    std::vector<uint8_t> bits;
    auto push_bits = [&](uint64_t v, int w) {
        for (int i = w - 1; i >= 0; --i) bits.push_back(static_cast<uint8_t>((v >> i) & 1ULL));
    };
    push_bits(static_cast<uint64_t>(p.header.prog_kind), 1);
    push_bits(static_cast<uint64_t>(p.header.in_port_mask), 32);
    push_bits(static_cast<uint64_t>(p.header.out_port_kind), 3);
    push_bits(static_cast<uint64_t>(p.header.param_argc & 15u), 4);
    push_bits(static_cast<uint64_t>(p.header.return_arity & 15u), 4);
    push_bits(static_cast<uint64_t>(p.header.dsl_tier) & 3u, 2);
    push_bits(static_cast<uint64_t>(p.header.default_carrier) & 3u, 2);
    push_bits(p.header.default_modulus, 64);
    push_bits(static_cast<uint64_t>(p.header.root_idx + 1), 16);
    push_bits(static_cast<uint64_t>(p.nodes.size()), 16);
    for (const auto& n : p.nodes) {
        push_bits(n.op & 31u, 5);
        push_bits(n.subop & 31u, 5);
        push_bits(static_cast<uint64_t>(n.carrier) & 3u, 2);
        push_bits(static_cast<uint64_t>(static_cast<int32_t>(n.bound_slot) + 1) & 31u, 5);
        push_bits(n.modulus, 64);
        push_bits(static_cast<uint64_t>(n.imm_i64), 64);
        for (int c = 0; c < 4; ++c) {
            push_bits(static_cast<uint64_t>(n.ch[static_cast<size_t>(c)] + 1) & 255u, 8);
        }
    }
    return bits;
}

inline bool decode_progobj_kraft_bits(const std::vector<uint8_t>& bits, size_t& pos, ProgObj& p) {
    auto read_bits = [&](int w, uint64_t& out) -> bool {
        if (pos + static_cast<size_t>(w) > bits.size()) return false;
        uint64_t v = 0;
        for (int i = 0; i < w; ++i) v = (v << 1) | (bits[pos++] & 1u);
        out = v;
        return true;
    };
    uint64_t pk = 0, imask = 0, opk = 0, argc = 0, arity = 0, tier = 0, car = 0, dmod = 0, r1 = 0, cnt = 0;
    if (!read_bits(1, pk) || !read_bits(32, imask) || !read_bits(3, opk) ||
        !read_bits(4, argc) || !read_bits(4, arity) || !read_bits(2, tier) ||
        !read_bits(2, car) || !read_bits(64, dmod) || !read_bits(16, r1) || !read_bits(16, cnt)) {
        return false;
    }
    if (cnt > 256u) return false;
    p = ProgObj{};
    p.header.prog_kind = static_cast<ProgKind>(pk);
    p.header.in_port_mask = static_cast<uint32_t>(imask);
    p.header.out_port_kind = static_cast<OutPortKind>(opk);
    p.header.param_argc = static_cast<uint8_t>(argc);
    p.header.return_arity = static_cast<uint8_t>(arity);
    p.header.dsl_tier = static_cast<fn_shared::DslTier>(tier);
    p.header.default_carrier = static_cast<fn_shared::CarrierTag>(car);
    p.header.default_modulus = dmod;
    p.header.root_idx = static_cast<int32_t>(r1) - 1;
    p.header.node_count = static_cast<uint32_t>(cnt);
    p.nodes.reserve(cnt);
    for (uint64_t i = 0; i < cnt; ++i) {
        uint64_t op = 0, sub = 0, ncar = 0, bs = 0, mod = 0, imm = 0;
        if (!read_bits(5, op) || !read_bits(5, sub) || !read_bits(2, ncar) ||
            !read_bits(5, bs) || !read_bits(64, mod) || !read_bits(64, imm)) {
            return false;
        }
        MetaNode n;
        n.op = static_cast<uint8_t>(op);
        n.subop = static_cast<uint8_t>(sub);
        n.carrier = static_cast<fn_shared::CarrierTag>(ncar);
        n.bound_slot = static_cast<int8_t>(static_cast<int32_t>(bs) - 1);
        n.modulus = mod;
        n.imm_i64 = static_cast<int64_t>(imm);
        for (int c = 0; c < 4; ++c) {
            uint64_t cv = 0;
            if (!read_bits(8, cv)) return false;
            n.ch[static_cast<size_t>(c)] = static_cast<int32_t>(cv) - 1;
        }
        p.nodes.push_back(n);
    }
    return true;
}

inline uint64_t compute_prog_kraft_bits(const ProgObj& p) {
    return static_cast<uint64_t>(encode_progobj_kraft_bits(p).size());
}

inline fn_shared::AstProgram to_shared_task_ast(const ProgObj& p, bool& ok) {
    ok = true;
    fn_shared::AstProgram out;
    out.param_argc = p.header.param_argc;
    out.return_arity = p.header.return_arity;
    out.dsl_tier = p.header.dsl_tier;
    out.default_carrier = p.header.default_carrier;
    out.default_modulus = p.header.default_modulus;
    out.root = p.header.root_idx;
    if (p.header.prog_kind != ProgKind::TaskProg) { ok = false; return out; }
    for (const auto& mn : p.nodes) {
        if (is_meta_op(mn.op) || mn.op > 14u) { ok = false; return out; }
        fn_shared::AstNode an;
        an.op = static_cast<fn_shared::AstOp>(mn.op);
        an.subop = mn.subop;
        an.carrier = mn.carrier;
        an.node_tier = (mn.op >= 11u) ? fn_shared::DslTier::Memory15 : fn_shared::DslTier::Core11;
        an.bound_slot = mn.bound_slot;
        an.modulus = mn.modulus;
        an.imm = mn.imm_i64;
        an.ch = mn.ch;
        out.nodes.push_back(an);
    }
    return out;
}

inline ProgObj from_shared_task_ast(const fn_shared::AstProgram& a) {
    ProgObj p;
    p.header.prog_kind = ProgKind::TaskProg;
    p.header.param_argc = a.param_argc;
    p.header.return_arity = a.return_arity;
    p.header.dsl_tier = a.dsl_tier;
    p.header.default_carrier = a.default_carrier;
    p.header.default_modulus = a.default_modulus;
    p.header.node_count = static_cast<uint32_t>(a.nodes.size());
    p.header.root_idx = a.root;
    for (const auto& an : a.nodes) {
        MetaNode mn;
        mn.op = static_cast<uint8_t>(an.op);
        mn.subop = an.subop;
        mn.carrier = an.carrier;
        mn.bound_slot = an.bound_slot;
        mn.modulus = an.modulus;
        mn.imm_i64 = an.imm;
        mn.ch = an.ch;
        p.nodes.push_back(mn);
    }
    return p;
}

inline std::string canonical_prog_sha256(const ProgObj& p) {
    fn_shared::Sha256 h;
    auto kb = encode_progobj_kraft_bits(p);
    h.update(kb.data(), kb.size());
    return h.digest_hex();
}

inline bool validate_prog_obj(
    ProgObj& p, FuelStack* fuel = nullptr, DualLedgerMeter* meter = nullptr, std::string* err = nullptr) {
    uint32_t cap = (p.header.prog_kind == ProgKind::TaskProg) ? kNTaskMax : kNMetaMax;
    if (p.nodes.empty() || p.nodes.size() > cap) {
        if (err) *err = "node_count out of bounds";
        return false;
    }
    if (p.header.root_idx < 0 || static_cast<size_t>(p.header.root_idx) >= p.nodes.size()) {
        if (err) *err = "root_idx out of bounds";
        return false;
    }
    p.header.node_count = static_cast<uint32_t>(p.nodes.size());
    std::vector<uint8_t> color(p.nodes.size(), 0u);
    std::function<bool(int32_t, uint32_t)> dfs = [&](int32_t idx, uint32_t scope_slots) -> bool {
        if (fuel && !fuel->spend(1, meter)) {
            if (err) *err = "TrapFuel during validation";
            return false;
        }
        if (meter) ++meter->nodes_copied_or_checked;
        if (idx < 0 || static_cast<size_t>(idx) >= p.nodes.size()) {
            if (err) *err = "child index out of range";
            return false;
        }
        if (color[static_cast<size_t>(idx)] == 1u) {
            if (err) *err = "cycle detected in ProgObj";
            return false;
        }
        MetaNode& nd = p.nodes[static_cast<size_t>(idx)];
        if (p.header.prog_kind == ProgKind::TaskProg && is_meta_op(nd.op)) {
            if (err) *err = "TaskProg cannot use MetaOp";
            return false;
        }
        if (nd.op == static_cast<uint8_t>(fn_shared::AstOp::Var)) {
            if (nd.subop >= scope_slots) {
                if (err) *err = "de Bruijn Var slot out of lexical scope";
                return false;
            }
        }
        color[static_cast<size_t>(idx)] = 1u;
        uint32_t sz = 1u;
        for (int c_i = 0; c_i < 4; ++c_i) {
            int32_t ch_id = nd.ch[static_cast<size_t>(c_i)];
            if (ch_id < 0) continue;
            uint32_t child_scope = scope_slots;
            if (nd.op == static_cast<uint8_t>(fn_shared::AstOp::Let) && c_i == 1) {
                child_scope = std::min<uint32_t>(16u, std::max(scope_slots, static_cast<uint32_t>(nd.subop + 1u)));
            } else if (nd.op == static_cast<uint8_t>(fn_shared::AstOp::ForRange) && c_i == 3) {
                child_scope = std::min<uint32_t>(16u, std::max(scope_slots, static_cast<uint32_t>(nd.subop + 2u)));
            } else if (nd.op == static_cast<uint8_t>(fn_shared::AstOp::WhileLoop) && (c_i == 0 || c_i == 2 || c_i == 3)) {
                child_scope = std::min<uint32_t>(16u, std::max(scope_slots, static_cast<uint32_t>(nd.subop + 1u)));
            }
            if (!dfs(ch_id, child_scope)) return false;
            sz += p.nodes[static_cast<size_t>(ch_id)].subtree_size;
        }
        nd.subtree_size = sz;
        color[static_cast<size_t>(idx)] = 2u;
        return true;
    };
    return dfs(p.header.root_idx, std::max<uint32_t>(1u, p.header.param_argc));
}

inline bool verify_organ_call_graph(
    const std::vector<ProgOrganSlot>& organs,
    CallGraphPolicy policy = CallGraphPolicy::FrozenAcyclicDAG,
    std::string* err = nullptr) {
    std::map<uint32_t, const ProgObj*> by_id;
    for (const auto& sl : organs) {
        if (sl.organ_id == 0u) {
            if (err) *err = "organ_id 0 is reserved";
            return false;
        }
        if (by_id.count(sl.organ_id)) {
            if (err) *err = "duplicate organ_id";
            return false;
        }
        ProgObj chk = sl.ast;
        if (!validate_prog_obj(chk, nullptr, nullptr, err)) return false;
        by_id[sl.organ_id] = &sl.ast;
    }

    std::map<uint32_t, std::vector<uint32_t>> adj;
    for (const auto& sl : organs) {
        for (const auto& nd : sl.ast.nodes) {
            if (nd.op == static_cast<uint8_t>(fn_shared::AstOp::CallOrgan)) {
                if (nd.imm_i64 <= 0) {
                    if (err) *err = "CallOrgan target must be positive organ_id";
                    return false;
                }
                uint32_t tid = static_cast<uint32_t>(nd.imm_i64);
                auto it = by_id.find(tid);
                if (it == by_id.end()) {
                    if (err) *err = "CallOrgan references missing organ_id";
                    return false;
                }
                if (sl.ast.header.prog_kind == ProgKind::TaskProg &&
                    it->second->header.prog_kind != ProgKind::TaskProg) {
                    if (err) *err = "TaskProg forbidden from calling higher-order LearnerProg";
                    return false;
                }
                adj[sl.organ_id].push_back(tid);
            }
        }
    }

    if (policy == CallGraphPolicy::FrozenAcyclicDAG) {
        std::map<uint32_t, uint8_t> color;
        std::function<bool(uint32_t)> visit = [&](uint32_t u) -> bool {
            color[u] = 1u;
            for (uint32_t v : adj[u]) {
                uint8_t cv = color[v];
                if (cv == 1u) {
                    if (err) *err = "cycle detected in organ call graph under FrozenAcyclicDAG";
                    return false;
                }
                if (cv == 0u && !visit(v)) return false;
            }
            color[u] = 2u;
            return true;
        };
        for (const auto& sl : organs) {
            if (color[sl.organ_id] == 0u && !visit(sl.organ_id)) return false;
        }
    }
    return true;
}

enum class MetaValKind : uint8_t {
    Scalar    = 0,
    Tuple     = 1,
    AstHandle = 2,
    CapHandle = 3,
    Action    = 4,
};

struct CapToken {
    uint64_t nonce{0};
    bool allow_env_query{false};
    bool allow_eval_ast{false};
    bool valid{false};

    bool operator==(const CapToken& o) const noexcept = default;
};

struct MetaValue {
    MetaValKind kind{MetaValKind::Scalar};
    fn_shared::RuntimeVal scalar{fn_shared::RuntimeVal::make_i128(0)};
    std::vector<MetaValue> tuple_elems{};
    int32_t ast_handle{-1};
    CapToken cap{};
    int64_t action_code{0};
    TaintSet taint_ids{}; // Passive shadow provenance; never alters value semantics

    static MetaValue make_scalar(int64_t v) {
        MetaValue m;
        m.kind = MetaValKind::Scalar;
        m.scalar = fn_shared::RuntimeVal::make_i128(v);
        return m;
    }

    static MetaValue make_runtime_scalar(const fn_shared::RuntimeVal& rv) {
        MetaValue m;
        m.kind = MetaValKind::Scalar;
        m.scalar = rv;
        return m;
    }

    static MetaValue make_handle(int32_t h) {
        MetaValue m;
        m.kind = MetaValKind::AstHandle;
        m.ast_handle = h;
        return m;
    }

    static MetaValue make_cap(CapToken c) {
        MetaValue m;
        m.kind = MetaValKind::CapHandle;
        m.cap = c;
        return m;
    }

    static MetaValue make_action(int64_t code) {
        MetaValue m;
        m.kind = MetaValKind::Action;
        m.action_code = code;
        return m;
    }

    static MetaValue make_tuple(std::vector<MetaValue> elems) {
        MetaValue m;
        m.kind = MetaValKind::Tuple;
        m.tuple_elems = std::move(elems);
        return m;
    }
};

struct ProgTaintShadow {
    TaintSet header_taint{};
    std::vector<TaintSet> node_taints{};
};

class MetaHandleArena {
public:
    explicit MetaHandleArena(uint64_t kernel_nonce = 0xA4F9E31C72B19D05ULL)
        : kernel_nonce_(kernel_nonce) {}

    CapToken mint_env_cap() const noexcept { return CapToken{kernel_nonce_ ^ 0x1111ULL, true, false, true}; }
    CapToken mint_eval_cap() const noexcept { return CapToken{kernel_nonce_ ^ 0x2222ULL, false, true, true}; }

    bool verify_env_cap(const CapToken& c) const noexcept {
        return c.valid && c.allow_env_query && c.nonce == (kernel_nonce_ ^ 0x1111ULL);
    }
    bool verify_eval_cap(const CapToken& c) const noexcept {
        return c.valid && c.allow_eval_ast && c.nonce == (kernel_nonce_ ^ 0x2222ULL);
    }

    int32_t alloc_prog(const ProgObj& p, const ProgTaintShadow* shadow = nullptr) {
        if (handles_.size() >= kMaxHandlesPerCall) return -1;
        int32_t id = static_cast<int32_t>(handles_.size());
        handles_.push_back(p);
        ProgTaintShadow sh;
        if (shadow) {
            sh = *shadow;
            sh.node_taints.resize(p.nodes.size());
        } else {
            sh.node_taints.resize(p.nodes.size());
        }
        shadows_.push_back(std::move(sh));
        return id;
    }

    const ProgObj* get(int32_t h) const noexcept {
        if (h < 0 || static_cast<size_t>(h) >= handles_.size()) return nullptr;
        return &handles_[static_cast<size_t>(h)];
    }

    const ProgTaintShadow* get_shadow(int32_t h) const noexcept {
        if (h < 0 || static_cast<size_t>(h) >= shadows_.size()) return nullptr;
        return &shadows_[static_cast<size_t>(h)];
    }

    void stamp_handle_taint(int32_t h, const TaintSet& extra) {
        if (extra.empty() || h < 0 || static_cast<size_t>(h) >= shadows_.size()) return;
        auto& sh = shadows_[static_cast<size_t>(h)];
        sh.header_taint = taint_union(sh.header_taint, extra);
        for (auto& nt : sh.node_taints) nt = taint_union(nt, extra);
    }

    // Extract taint strictly from nodes reachable from root_idx (dead arena nodes contribute zero taint)
    TaintSet extract_reachable_taint(int32_t h) const {
        const ProgObj* p = get(h);
        const ProgTaintShadow* sh = get_shadow(h);
        if (!p || !sh || p->header.root_idx < 0 || static_cast<size_t>(p->header.root_idx) >= p->nodes.size()) {
            return {};
        }
        TaintSet acc = sh->header_taint;
        std::vector<uint8_t> vis(p->nodes.size(), 0u);
        std::function<void(int32_t)> walk = [&](int32_t idx) {
            if (idx < 0 || static_cast<size_t>(idx) >= p->nodes.size()) return;
            size_t u = static_cast<size_t>(idx);
            if (vis[u]) return;
            vis[u] = 1u;
            if (u < sh->node_taints.size()) acc = taint_union(acc, sh->node_taints[u]);
            for (int32_t c : p->nodes[u].ch) {
                if (c >= 0) walk(c);
            }
        };
        walk(p->header.root_idx);
        return acc;
    }

    int64_t ast_inspect(
        int32_t h, int32_t idx, uint8_t field_id, FuelStack& fuel, DualLedgerMeter& meter,
        TaintSet* inspected_taint_out = nullptr) {
        if (meter.ast_meta_ops++, !fuel.spend(1, &meter)) return -1;
        const ProgObj* p = get(h);
        if (!p) return -1;
        const ProgTaintShadow* sh = get_shadow(h);
        if (idx == -1) {
            if (inspected_taint_out && sh) *inspected_taint_out = sh->header_taint;
            switch (field_id) {
                case 0: return static_cast<int64_t>(p->header.prog_kind);
                case 1: return static_cast<int64_t>(p->header.in_port_mask);
                case 2: return static_cast<int64_t>(p->header.out_port_kind);
                case 3: return static_cast<int64_t>(p->header.param_argc);
                case 4: return static_cast<int64_t>(p->header.return_arity);
                case 5: return static_cast<int64_t>(p->header.dsl_tier);
                case 6: return static_cast<int64_t>(p->header.default_carrier);
                case 7: return static_cast<int64_t>(p->header.default_modulus);
                case 8: return static_cast<int64_t>(p->nodes.size());
                case 9: return static_cast<int64_t>(p->header.root_idx);
                default: return -1;
            }
        }
        if (idx < 0 || static_cast<size_t>(idx) >= p->nodes.size()) return -1;
        if (inspected_taint_out && sh && static_cast<size_t>(idx) < sh->node_taints.size()) {
            *inspected_taint_out = taint_union(sh->header_taint, sh->node_taints[static_cast<size_t>(idx)]);
        }
        const MetaNode& n = p->nodes[static_cast<size_t>(idx)];
        switch (field_id) {
            case 0: return static_cast<int64_t>(n.op);
            case 1: return static_cast<int64_t>(n.subop);
            case 2: return static_cast<int64_t>(n.carrier);
            case 3: return static_cast<int64_t>(n.bound_slot);
            case 4: return static_cast<int64_t>(n.modulus);
            case 5: return n.imm_i64;
            case 6: return static_cast<int64_t>(n.ch[0]);
            case 7: return static_cast<int64_t>(n.ch[1]);
            case 8: return static_cast<int64_t>(n.ch[2]);
            case 9: return static_cast<int64_t>(n.ch[3]);
            case 10: return static_cast<int64_t>(n.subtree_size);
            default: return -1;
        }
    }

    int32_t ast_construct_header(
        const ProgHeader& hdr, FuelStack& fuel, DualLedgerMeter& meter,
        const TaintSet& hdr_taint = {}) {
        ++meter.ast_meta_ops;
        if (!fuel.spend(1, &meter)) return -1;
        ProgObj p;
        p.header = hdr;
        p.header.node_count = 0;
        p.header.root_idx = -1;
        ProgTaintShadow sh;
        sh.header_taint = hdr_taint;
        return alloc_prog(p, &sh);
    }

    int32_t ast_construct_push(
        int32_t h_base, const MetaNode& nd, FuelStack& fuel, DualLedgerMeter& meter,
        bool auto_set_root = true, const TaintSet& new_node_taint = {}) {
        ++meter.ast_meta_ops;
        const ProgObj* base = get(h_base);
        const ProgTaintShadow* bsh = get_shadow(h_base);
        if (!base) return -1;
        uint32_t cap = (base->header.prog_kind == ProgKind::TaskProg) ? kNTaskMax : kNMetaMax;
        if (base->nodes.size() >= cap) return -1;

        if (!fuel.spend(1, &meter)) return -1;
        ProgObj next;
        next.header = base->header;
        next.nodes.reserve(base->nodes.size() + 1u);
        for (const auto& existing : base->nodes) {
            if (!fuel.spend(1, &meter)) return -1;
            ++meter.nodes_copied_or_checked;
            next.nodes.push_back(existing);
        }
        uint32_t arity = 0;
        for (int32_t c : nd.ch) {
            if (c >= 0) {
                ++arity;
                if (static_cast<size_t>(c) >= base->nodes.size()) return -1;
            }
        }
        if (!fuel.spend(1u + arity, &meter)) return -1;
        int32_t new_idx = next.add_node(nd);
        if (auto_set_root) {
            next.header.root_idx = new_idx;
            std::string err;
            if (!validate_prog_obj(next, &fuel, &meter, &err)) return -1;
        }
        ProgTaintShadow nsh;
        if (bsh) nsh = *bsh;
        nsh.node_taints.resize(base->nodes.size());
        nsh.node_taints.push_back(new_node_taint);
        return alloc_prog(next, &nsh);
    }

    int32_t ast_construct_set_root(
        int32_t h_base, int32_t root_idx, FuelStack& fuel, DualLedgerMeter& meter,
        const TaintSet& root_taint = {}) {
        ++meter.ast_meta_ops;
        const ProgObj* base = get(h_base);
        const ProgTaintShadow* bsh = get_shadow(h_base);
        if (!base) return -1;
        if (!fuel.spend(1, &meter)) return -1;
        ProgObj next;
        next.header = base->header;
        next.nodes.reserve(base->nodes.size());
        for (const auto& existing : base->nodes) {
            if (!fuel.spend(1, &meter)) return -1;
            ++meter.nodes_copied_or_checked;
            next.nodes.push_back(existing);
        }
        next.header.root_idx = root_idx;
        std::string err;
        if (!validate_prog_obj(next, &fuel, &meter, &err)) return -1;
        ProgTaintShadow nsh;
        if (bsh) nsh = *bsh;
        nsh.header_taint = taint_union(nsh.header_taint, root_taint);
        nsh.node_taints.resize(next.nodes.size());
        return alloc_prog(next, &nsh);
    }

    int32_t ast_splice(
        int32_t h_base, int32_t target_idx, int32_t h_sub, FuelStack& fuel, DualLedgerMeter& meter,
        const TaintSet& op_taint = {}) {
        ++meter.ast_meta_ops;
        const ProgObj* base = get(h_base);
        const ProgObj* sub = get(h_sub);
        const ProgTaintShadow* bsh = get_shadow(h_base);
        const ProgTaintShadow* ssh = get_shadow(h_sub);
        if (!base || !sub) return -1;
        if (target_idx < 0 || static_cast<size_t>(target_idx) >= base->nodes.size()) return -1;
        if (sub->header.root_idx < 0 || static_cast<size_t>(sub->header.root_idx) >= sub->nodes.size()) return -1;

        ProgObj next;
        next.header = base->header;
        ProgTaintShadow nsh;
        if (bsh) nsh.header_taint = taint_union(bsh->header_taint, op_taint);
        std::map<int32_t, int32_t> base_map;
        std::map<int32_t, int32_t> sub_map;

        std::function<int32_t(const ProgObj*, const ProgTaintShadow*, int32_t, std::map<int32_t, int32_t>&, const TaintSet&)> copy_sub =
            [&](const ProgObj* src, const ProgTaintShadow* src_sh, int32_t idx, std::map<int32_t, int32_t>& memo, const TaintSet& extra_t) -> int32_t {
            if (!fuel.spend(1, &meter)) return -2;
            ++meter.nodes_copied_or_checked;
            auto it = memo.find(idx);
            if (it != memo.end()) return it->second;
            const MetaNode& sn = src->nodes[static_cast<size_t>(idx)];
            MetaNode dst = sn;
            for (int c = 0; c < 4; ++c) {
                if (sn.ch[static_cast<size_t>(c)] < 0) continue;
                int32_t nc = copy_sub(src, src_sh, sn.ch[static_cast<size_t>(c)], memo, extra_t);
                if (nc == -2) return -2;
                dst.ch[static_cast<size_t>(c)] = nc;
            }
            uint32_t cap = (next.header.prog_kind == ProgKind::TaskProg) ? kNTaskMax : kNMetaMax;
            if (next.nodes.size() >= cap) return -2;
            int32_t id = next.add_node(dst);
            TaintSet nt = extra_t;
            if (src_sh && static_cast<size_t>(idx) < src_sh->node_taints.size()) {
                nt = taint_union(nt, src_sh->node_taints[static_cast<size_t>(idx)]);
            }
            if (src_sh) nt = taint_union(nt, src_sh->header_taint);
            nsh.node_taints.push_back(std::move(nt));
            memo[idx] = id;
            return id;
        };

        std::function<int32_t(int32_t)> rebuild = [&](int32_t idx) -> int32_t {
            if (!fuel.spend(1, &meter)) return -2;
            ++meter.nodes_copied_or_checked;
            if (idx == target_idx) return copy_sub(sub, ssh, sub->header.root_idx, sub_map, op_taint);
            auto it = base_map.find(idx);
            if (it != base_map.end()) return it->second;
            const MetaNode& bn = base->nodes[static_cast<size_t>(idx)];
            MetaNode dst = bn;
            for (int c = 0; c < 4; ++c) {
                if (bn.ch[static_cast<size_t>(c)] < 0) continue;
                int32_t nc = rebuild(bn.ch[static_cast<size_t>(c)]);
                if (nc == -2) return -2;
                dst.ch[static_cast<size_t>(c)] = nc;
            }
            uint32_t cap = (next.header.prog_kind == ProgKind::TaskProg) ? kNTaskMax : kNMetaMax;
            if (next.nodes.size() >= cap) return -2;
            int32_t id = next.add_node(dst);
            TaintSet nt = op_taint;
            if (bsh && static_cast<size_t>(idx) < bsh->node_taints.size()) {
                nt = taint_union(nt, bsh->node_taints[static_cast<size_t>(idx)]);
            }
            nsh.node_taints.push_back(std::move(nt));
            base_map[idx] = id;
            return id;
        };

        int32_t new_root = rebuild(base->header.root_idx);
        if (new_root < 0) return -1;
        next.header.root_idx = new_root;
        std::string err;
        if (!validate_prog_obj(next, &fuel, &meter, &err)) return -1;
        return alloc_prog(next, &nsh);
    }

    struct AntiUnifyResult {
        bool ok{false};
        int32_t schema_handle{-1};
        std::vector<int32_t> fillers_a{};
        std::vector<int32_t> fillers_b{};
    };

    AntiUnifyResult anti_unify_raw(
        int32_t ha, int32_t hb, FuelStack& fuel, DualLedgerMeter& meter,
        const TaintSet& op_taint = {}) {
        ++meter.ast_meta_ops;
        AntiUnifyResult res;
        const ProgObj* pa = get(ha);
        const ProgObj* pb = get(hb);
        const ProgTaintShadow* sha = get_shadow(ha);
        const ProgTaintShadow* shb = get_shadow(hb);
        if (!pa || !pb) return res;
        if (pa->header.root_idx < 0 || pb->header.root_idx < 0) return res;

        ProgObj schema;
        schema.header = pa->header;
        ProgTaintShadow scm_sh;
        scm_sh.header_taint = op_taint;
        if (sha) scm_sh.header_taint = taint_union(scm_sh.header_taint, sha->header_taint);
        if (shb) scm_sh.header_taint = taint_union(scm_sh.header_taint, shb->header_taint);

        uint8_t next_hole = 0;
        std::map<std::pair<int32_t, int32_t>, int32_t> memo;

        auto extract_subtree = [&](const ProgObj* src, const ProgTaintShadow* src_sh, int32_t ridx) -> int32_t {
            ProgObj sub;
            sub.header = src->header;
            ProgTaintShadow sub_sh;
            if (src_sh) sub_sh.header_taint = taint_union(src_sh->header_taint, op_taint);
            std::map<int32_t, int32_t> s_memo;
            std::function<int32_t(int32_t)> cp = [&](int32_t u) -> int32_t {
                if (!fuel.spend(1, &meter)) return -2;
                ++meter.nodes_copied_or_checked;
                auto it = s_memo.find(u);
                if (it != s_memo.end()) return it->second;
                MetaNode dst = src->nodes[static_cast<size_t>(u)];
                for (int c = 0; c < 4; ++c) {
                    if (dst.ch[static_cast<size_t>(c)] >= 0) {
                        int32_t nc = cp(dst.ch[static_cast<size_t>(c)]);
                        if (nc == -2) return -2;
                        dst.ch[static_cast<size_t>(c)] = nc;
                    }
                }
                int32_t id = sub.add_node(dst);
                TaintSet nt = op_taint;
                if (src_sh && static_cast<size_t>(u) < src_sh->node_taints.size()) {
                    nt = taint_union(nt, src_sh->node_taints[static_cast<size_t>(u)]);
                }
                sub_sh.node_taints.push_back(std::move(nt));
                s_memo[u] = id;
                return id;
            };
            int32_t nr = cp(ridx);
            if (nr < 0) return -1;
            sub.header.root_idx = nr;
            return alloc_prog(sub, &sub_sh);
        };

        std::function<int32_t(int32_t, int32_t)> lgg = [&](int32_t ia, int32_t ib) -> int32_t {
            if (!fuel.spend(1, &meter)) return -2;
            ++meter.nodes_copied_or_checked;
            auto it = memo.find({ia, ib});
            if (it != memo.end()) return it->second;
            const MetaNode& na = pa->nodes[static_cast<size_t>(ia)];
            const MetaNode& nb = pb->nodes[static_cast<size_t>(ib)];
            TaintSet pair_t = op_taint;
            if (sha && static_cast<size_t>(ia) < sha->node_taints.size()) pair_t = taint_union(pair_t, sha->node_taints[static_cast<size_t>(ia)]);
            if (shb && static_cast<size_t>(ib) < shb->node_taints.size()) pair_t = taint_union(pair_t, shb->node_taints[static_cast<size_t>(ib)]);

            bool same_head = (na.op == nb.op && na.subop == nb.subop && na.bound_slot == nb.bound_slot &&
                              na.carrier == nb.carrier && na.modulus == nb.modulus && na.imm_i64 == nb.imm_i64);
            if (same_head) {
                bool ch_shape_eq = true;
                for (int c = 0; c < 4; ++c) {
                    if ((na.ch[static_cast<size_t>(c)] >= 0) != (nb.ch[static_cast<size_t>(c)] >= 0)) {
                        ch_shape_eq = false;
                        break;
                    }
                }
                if (ch_shape_eq) {
                    MetaNode dst = na;
                    for (int c = 0; c < 4; ++c) {
                        if (na.ch[static_cast<size_t>(c)] >= 0) {
                            int32_t nc = lgg(na.ch[static_cast<size_t>(c)], nb.ch[static_cast<size_t>(c)]);
                            if (nc == -2) return -2;
                            dst.ch[static_cast<size_t>(c)] = nc;
                        }
                    }
                    int32_t id = schema.add_node(dst);
                    scm_sh.node_taints.push_back(std::move(pair_t));
                    memo[{ia, ib}] = id;
                    return id;
                }
            }
            if (next_hole >= 16u) return -2;
            MetaNode hole;
            hole.op = static_cast<uint8_t>(fn_shared::AstOp::Var);
            hole.subop = static_cast<uint8_t>(fn_shared::kPatternHoleBase + next_hole++);
            hole.carrier = na.carrier;
            int32_t fa = extract_subtree(pa, sha, ia);
            int32_t fb = extract_subtree(pb, shb, ib);
            if (fa < 0 || fb < 0) return -2;
            res.fillers_a.push_back(fa);
            res.fillers_b.push_back(fb);
            int32_t id = schema.add_node(hole);
            scm_sh.node_taints.push_back(std::move(pair_t));
            memo[{ia, ib}] = id;
            return id;
        };

        int32_t sr = lgg(pa->header.root_idx, pb->header.root_idx);
        if (sr < 0) return res;
        schema.header.root_idx = sr;
        res.schema_handle = alloc_prog(schema, &scm_sh);
        res.ok = (res.schema_handle >= 0);
        return res;
    }

private:
    uint64_t kernel_nonce_;
    std::deque<ProgObj> handles_{};
    std::deque<ProgTaintShadow> shadows_{};
};

enum class ConstructCmdKind : uint8_t {
    InitHeader = 0,
    PushNode   = 1,
    SetRoot    = 2,
};

struct ConstructCmd {
    ConstructCmdKind kind{ConstructCmdKind::InitHeader};
    ProgHeader hdr{};
    MetaNode node{};
    int32_t root_idx{-1};
};

inline std::vector<ConstructCmd> emit_construct_trace(const ProgObj& target) {
    std::vector<ConstructCmd> cmds;
    cmds.push_back(ConstructCmd{ConstructCmdKind::InitHeader, target.header, {}, -1});
    for (const auto& n : target.nodes) cmds.push_back(ConstructCmd{ConstructCmdKind::PushNode, {}, n, -1});
    cmds.push_back(ConstructCmd{ConstructCmdKind::SetRoot, {}, {}, target.header.root_idx});
    return cmds;
}

inline bool replay_construct_trace(
    const std::vector<ConstructCmd>& cmds, ProgObj& out, FuelStack& fuel, DualLedgerMeter& meter) {
    MetaHandleArena arena;
    int32_t cur = -1;
    for (const auto& cmd : cmds) {
        if (cmd.kind == ConstructCmdKind::InitHeader) {
            cur = arena.ast_construct_header(cmd.hdr, fuel, meter);
        } else if (cmd.kind == ConstructCmdKind::PushNode) {
            cur = arena.ast_construct_push(cur, cmd.node, fuel, meter, false);
        } else {
            cur = arena.ast_construct_set_root(cur, cmd.root_idx, fuel, meter);
        }
        if (cur < 0) return false;
    }
    const ProgObj* fin = arena.get(cur);
    if (!fin) return false;
    out = *fin;
    return true;
}

struct MetaExecResult {
    fn_shared::ExecStatus status{fn_shared::ExecStatus::Ok};
    MetaValue val{};
    uint64_t ticks_spent{0};
    uint64_t cpu_ns_spent{0};
    uint64_t wall_ns_spent{0};
    uint64_t observer_cpu_ns_spent{0};
    TaintSet called_organ_ids{};
    TaintSet consumed_organ_ids{};
    std::string trap_reason{};
};

using EnvQueryCallback = std::function<bool(const fn_shared::RuntimeVal&, fn_shared::RuntimeVal&)>;

inline TaintSet collect_metavalue_consumed_taint(const MetaValue& mv, const MetaHandleArena& arena) {
    TaintSet out = mv.taint_ids;
    if (mv.kind == MetaValKind::AstHandle) {
        out = taint_union(out, arena.extract_reachable_taint(mv.ast_handle));
    } else if (mv.kind == MetaValKind::Tuple) {
        for (const auto& el : mv.tuple_elems) {
            out = taint_union(out, collect_metavalue_consumed_taint(el, arena));
        }
    }
    return out;
}

inline void stamp_metavalue_taint(MetaValue& mv, MetaHandleArena& arena, const TaintSet& extra) {
    if (extra.empty()) return;
    mv.taint_ids = taint_union(mv.taint_ids, extra);
    if (mv.kind == MetaValKind::AstHandle) {
        arena.stamp_handle_taint(mv.ast_handle, extra);
    } else if (mv.kind == MetaValKind::Tuple) {
        for (auto& el : mv.tuple_elems) stamp_metavalue_taint(el, arena, extra);
    }
}

inline MetaExecResult eval_prog_obj(
    const ProgObj& prog,
    const std::vector<MetaValue>& inputs,
    const std::vector<__int128>& arr,
    const std::vector<fn_shared::OrganPayload>& k_organs,
    MetaHandleArena& arena,
    FuelStack& fuel,
    DualLedgerMeter& meter,
    const EnvQueryCallback& env_cb = {},
    uint32_t max_probes = kDefaultBTaskProbes,
    bool nested_task_mode = false,
    const std::vector<ProgOrganSlot>* prog_organs = nullptr,
    bool enable_lineage_tracking = false,
    CallGraphPolicy call_policy = CallGraphPolicy::FrozenAcyclicDAG,
    uint32_t call_depth = 0u,
    const std::vector<uint32_t>* active_call_chain = nullptr) {
    MetaExecResult res;
    uint64_t t0 = meter.vm_ticks;
    uint64_t c0_ns = read_thread_cpu_ns();
    uint64_t w0_ns = read_monotonic_wall_ns();
    uint64_t obs_ns_acc = 0ULL;

    auto finalize_clocks = [&]() {
        uint64_t dc = read_thread_cpu_ns() - c0_ns;
        uint64_t dw = read_monotonic_wall_ns() - w0_ns;
        res.ticks_spent = meter.vm_ticks - t0;
        res.cpu_ns_spent = dc;
        res.wall_ns_spent = dw;
        res.observer_cpu_ns_spent = obs_ns_acc;
        if (call_depth == 0u) {
            meter.cpu_time_ns += dc;
            meter.wall_clock_ns += dw;
            meter.observer_cpu_ns += obs_ns_acc;
        }
    };

    if (prog.header.prog_kind == ProgKind::TaskProg && (!prog_organs || prog_organs->empty())) {
        bool conv_ok = false;
        fn_shared::AstProgram ast = to_shared_task_ast(prog, conv_ok);
        if (!conv_ok) {
            res.status = fn_shared::ExecStatus::TrapInvalid;
            res.trap_reason = "TaskProg failed conversion";
            finalize_clocks();
            return res;
        }
        std::vector<fn_shared::RuntimeVal> rparams;
        for (const auto& mv : inputs) {
            if (mv.kind != MetaValKind::Scalar) {
                res.status = fn_shared::ExecStatus::TrapInvalid;
                res.trap_reason = "TaskProg received non-Scalar argument";
                finalize_clocks();
                return res;
            }
            rparams.push_back(mv.scalar);
        }
        uint64_t min_rem = fuel.min_remaining();
        fn_shared::VmExecOptions opts;
        opts.fuel = min_rem;
        auto vr = fn_shared::eval_ast(ast, rparams, arr, k_organs, opts);
        if (vr.status == fn_shared::ExecStatus::TrapFuel || vr.ticks > min_rem) {
            if (min_rem > 0ULL) (void)fuel.spend(min_rem, &meter);
            fuel.exhausted = true;
            res.status = fn_shared::ExecStatus::TrapFuel;
            res.trap_reason = fuel.physical_timeout ? "Physical CPU/wall budget exhausted" : "Shared FuelStack exhausted";
            finalize_clocks();
            return res;
        }
        uint64_t spend_amt = std::max<uint64_t>(1ULL, vr.ticks);
        if (!fuel.spend(spend_amt, &meter)) {
            res.status = fn_shared::ExecStatus::TrapFuel;
            res.trap_reason = fuel.physical_timeout ? "Physical CPU/wall budget exhausted" : "Shared FuelStack exhausted";
            finalize_clocks();
            return res;
        }
        res.status = vr.status;
        res.val.kind = MetaValKind::Scalar;
        res.val.scalar = vr.val;
        if (enable_lineage_tracking && res.status == fn_shared::ExecStatus::Ok) {
            uint64_t tc0 = read_thread_cpu_ns();
            for (const auto& mv : inputs) res.val.taint_ids = taint_union(res.val.taint_ids, mv.taint_ids);
            res.consumed_organ_ids = res.val.taint_ids;
            obs_ns_acc += (read_thread_cpu_ns() - tc0);
        }
        finalize_clocks();
        return res;
    }

    std::array<MetaValue, 16> slots{};
    for (size_t i = 0; i < inputs.size() && i < 16; ++i) slots[i] = inputs[i];

    std::vector<std::vector<__int128>> mem_buffers{};
    size_t total_buf_elems = 0;
    std::vector<TaintSet> ctrl_taint_stack{TaintSet{}};

    auto cur_ctrl_taint = [&]() -> const TaintSet& {
        return ctrl_taint_stack.back();
    };

    std::function<bool(int32_t, MetaValue&)> ev = [&](int32_t idx, MetaValue& out) -> bool {
        if (!fuel.spend(1, &meter)) {
            res.status = fn_shared::ExecStatus::TrapFuel;
            res.trap_reason = fuel.physical_timeout ? "Mid-execution CPU/wall timeout" : "Fuel exhausted in ProgObj";
            return false;
        }
        if (idx < 0 || static_cast<size_t>(idx) >= prog.nodes.size()) {
            res.status = fn_shared::ExecStatus::TrapInvalid;
            res.trap_reason = "Invalid node index";
            return false;
        }
        const MetaNode& n = prog.nodes[static_cast<size_t>(idx)];
        if (is_meta_op(n.op)) {
            if (nested_task_mode || prog.header.prog_kind == ProgKind::TaskProg) {
                res.status = fn_shared::ExecStatus::TrapInvalid;
                res.trap_reason = "TaskProg forbidden from MetaOp";
                return false;
            }
            MetaOp mop = static_cast<MetaOp>(n.op);
            switch (mop) {
                case MetaOp::QueryEnv: {
                    MetaValue capv, xv;
                    if (!ev(n.ch[0], capv) || !ev(n.ch[1], xv)) return false;
                    if (capv.kind != MetaValKind::CapHandle || !arena.verify_env_cap(capv.cap) ||
                        xv.kind != MetaValKind::Scalar) {
                        res.status = fn_shared::ExecStatus::TrapInvalid;
                        res.trap_reason = "MetaTrap_NoCap on QueryEnv";
                        return false;
                    }
                    if (!env_cb || meter.env_probes >= max_probes) {
                        res.status = fn_shared::ExecStatus::TrapFuel;
                        res.trap_reason = "QueryEnv probe budget exhausted";
                        return false;
                    }
                    ++meter.ast_meta_ops;
                    ++meter.env_probes;
                    fn_shared::RuntimeVal y;
                    if (!env_cb(xv.scalar, y)) {
                        res.status = fn_shared::ExecStatus::TrapInvalid;
                        res.trap_reason = "QueryEnv oracle failed";
                        return false;
                    }
                    out = MetaValue::make_runtime_scalar(y);
                    if (enable_lineage_tracking) {
                        uint64_t tc0 = read_thread_cpu_ns();
                        out.taint_ids = taint_union(xv.taint_ids, cur_ctrl_taint());
                        obs_ns_acc += (read_thread_cpu_ns() - tc0);
                    }
                    return true;
                }
                case MetaOp::AstInspect: {
                    MetaValue hv, idxv, fv;
                    if (!ev(n.ch[0], hv) || !ev(n.ch[1], idxv) || !ev(n.ch[2], fv)) return false;
                    if (hv.kind != MetaValKind::AstHandle || idxv.kind != MetaValKind::Scalar || fv.kind != MetaValKind::Scalar) {
                        res.status = fn_shared::ExecStatus::TrapInvalid;
                        res.trap_reason = "AstInspect requires (AstHandle, Scalar, Scalar)";
                        return false;
                    }
                    TaintSet insp_t{};
                    int64_t val = arena.ast_inspect(
                        hv.ast_handle, static_cast<int32_t>(idxv.scalar.lanes[0]),
                        static_cast<uint8_t>(fv.scalar.lanes[0]), fuel, meter,
                        enable_lineage_tracking ? &insp_t : nullptr);
                    out = MetaValue::make_scalar(val);
                    if (enable_lineage_tracking) {
                        uint64_t tc0 = read_thread_cpu_ns();
                        out.taint_ids = taint_union(taint_union(hv.taint_ids, insp_t),
                                                    taint_union(taint_union(idxv.taint_ids, fv.taint_ids), cur_ctrl_taint()));
                        obs_ns_acc += (read_thread_cpu_ns() - tc0);
                    }
                    return !fuel.exhausted;
                }
                case MetaOp::AstConstruct: {
                    if (n.subop == 0) {
                        ProgHeader hdr;
                        hdr.prog_kind = (n.imm_i64 != 0) ? ProgKind::LearnerProg : ProgKind::TaskProg;
                        hdr.param_argc = std::max<uint8_t>(1u, static_cast<uint8_t>(n.bound_slot >= 0 ? n.bound_slot : 1));
                        hdr.default_carrier = n.carrier;
                        hdr.default_modulus = n.modulus;
                        TaintSet ht{};
                        if (enable_lineage_tracking) {
                            uint64_t tc0 = read_thread_cpu_ns();
                            ht = cur_ctrl_taint();
                            obs_ns_acc += (read_thread_cpu_ns() - tc0);
                        }
                        int32_t nh = arena.ast_construct_header(hdr, fuel, meter, ht);
                        if (nh < 0) { res.status = fn_shared::ExecStatus::TrapFuel; return false; }
                        out = MetaValue::make_handle(nh);
                        out.taint_ids = ht;
                        return true;
                    } else {
                        MetaValue basev;
                        if (!ev(n.ch[0], basev) || basev.kind != MetaValKind::AstHandle) {
                            res.status = fn_shared::ExecStatus::TrapInvalid;
                            return false;
                        }
                        int32_t c0 = -1, c1 = -1;
                        int64_t dyn_imm = n.imm_i64;
                        TaintSet arg_t{};
                        if (n.ch[1] >= 0) {
                            MetaValue v1; if (!ev(n.ch[1], v1)) return false;
                            if (v1.kind != MetaValKind::Scalar) { res.status = fn_shared::ExecStatus::TrapInvalid; return false; }
                            c0 = static_cast<int32_t>(v1.scalar.lanes[0]);
                            if (enable_lineage_tracking) arg_t = taint_union(arg_t, v1.taint_ids);
                        }
                        if (n.ch[2] >= 0) {
                            MetaValue v2; if (!ev(n.ch[2], v2)) return false;
                            if (v2.kind != MetaValKind::Scalar) { res.status = fn_shared::ExecStatus::TrapInvalid; return false; }
                            c1 = static_cast<int32_t>(v2.scalar.lanes[0]);
                            if (enable_lineage_tracking) arg_t = taint_union(arg_t, v2.taint_ids);
                        }
                        if (n.ch[3] >= 0) {
                            MetaValue v3; if (!ev(n.ch[3], v3)) return false;
                            if (v3.kind != MetaValKind::Scalar) { res.status = fn_shared::ExecStatus::TrapInvalid; return false; }
                            dyn_imm = static_cast<int64_t>(v3.scalar.lanes[0]);
                            if (enable_lineage_tracking) arg_t = taint_union(arg_t, v3.taint_ids);
                        }
                        MetaNode nn;
                        nn.op = static_cast<uint8_t>(n.bound_slot >= 0 ? n.bound_slot : 0);
                        nn.subop = static_cast<uint8_t>(n.subop - 1u);
                        nn.carrier = n.carrier;
                        nn.modulus = n.modulus;
                        nn.imm_i64 = dyn_imm;
                        nn.ch = {c0, c1, -1, -1};
                        TaintSet nd_t{};
                        if (enable_lineage_tracking) {
                            uint64_t tc0 = read_thread_cpu_ns();
                            nd_t = taint_union(taint_union(basev.taint_ids, arg_t), cur_ctrl_taint());
                            obs_ns_acc += (read_thread_cpu_ns() - tc0);
                        }
                        int32_t nh = arena.ast_construct_push(basev.ast_handle, nn, fuel, meter, true, nd_t);
                        if (nh < 0) {
                            res.status = fuel.exhausted ? fn_shared::ExecStatus::TrapFuel : fn_shared::ExecStatus::TrapInvalid;
                            return false;
                        }
                        out = MetaValue::make_handle(nh);
                        out.taint_ids = nd_t;
                        return true;
                    }
                }
                case MetaOp::AstSplice: {
                    MetaValue bv, tidv, sv;
                    if (!ev(n.ch[0], bv) || !ev(n.ch[1], tidv) || !ev(n.ch[2], sv)) return false;
                    if (bv.kind != MetaValKind::AstHandle || tidv.kind != MetaValKind::Scalar || sv.kind != MetaValKind::AstHandle) {
                        res.status = fn_shared::ExecStatus::TrapInvalid;
                        return false;
                    }
                    TaintSet sp_t{};
                    if (enable_lineage_tracking) {
                        uint64_t tc0 = read_thread_cpu_ns();
                        sp_t = taint_union(taint_union(bv.taint_ids, sv.taint_ids),
                                           taint_union(tidv.taint_ids, cur_ctrl_taint()));
                        obs_ns_acc += (read_thread_cpu_ns() - tc0);
                    }
                    int32_t nh = arena.ast_splice(
                        bv.ast_handle, static_cast<int32_t>(tidv.scalar.lanes[0]), sv.ast_handle, fuel, meter, sp_t);
                    if (nh < 0) {
                        res.status = fuel.exhausted ? fn_shared::ExecStatus::TrapFuel : fn_shared::ExecStatus::TrapInvalid;
                        return false;
                    }
                    out = MetaValue::make_handle(nh);
                    out.taint_ids = sp_t;
                    return true;
                }
                case MetaOp::EvalAst: {
                    MetaValue capv, hv, xv, fv;
                    if (!ev(n.ch[0], capv) || !ev(n.ch[1], hv) || !ev(n.ch[2], xv) || !ev(n.ch[3], fv)) return false;
                    if (capv.kind != MetaValKind::CapHandle || !arena.verify_eval_cap(capv.cap) ||
                        hv.kind != MetaValKind::AstHandle || fv.kind != MetaValKind::Scalar) {
                        res.status = fn_shared::ExecStatus::TrapInvalid;
                        res.trap_reason = "MetaTrap_NoCap or invalid handle on EvalAst";
                        return false;
                    }
                    if (call_depth >= 32u) {
                        res.status = fn_shared::ExecStatus::TrapFuel;
                        return false;
                    }
                    const ProgObj* subp = arena.get(hv.ast_handle);
                    if (!subp) {
                        res.status = fn_shared::ExecStatus::TrapInvalid;
                        return false;
                    }
                    ++meter.ast_meta_ops;
                    uint64_t req_f = (fv.scalar.lanes[0] > 0) ? static_cast<uint64_t>(fv.scalar.lanes[0]) : 1ULL;
                    if (!fuel.push_frame(req_f)) {
                        res.status = fn_shared::ExecStatus::TrapFuel;
                        return false;
                    }
                    std::vector<MetaValue> sub_in;
                    if (xv.kind == MetaValKind::Tuple && subp->header.param_argc > 1u) {
                        sub_in = xv.tuple_elems;
                    } else {
                        sub_in.push_back(xv);
                    }
                    MetaExecResult subr = eval_prog_obj(
                        *subp, sub_in, arr, k_organs, arena, fuel, meter, {}, 0,
                        subp->header.prog_kind == ProgKind::TaskProg,
                        prog_organs, enable_lineage_tracking, call_policy, call_depth + 1u, active_call_chain);
                    fuel.pop_frame();
                    obs_ns_acc += subr.observer_cpu_ns_spent;
                    if (enable_lineage_tracking) {
                        res.called_organ_ids = taint_union(res.called_organ_ids, subr.called_organ_ids);
                    }
                    if (subr.status == fn_shared::ExecStatus::TrapFuel || fuel.exhausted) {
                        res.status = fn_shared::ExecStatus::TrapFuel;
                        res.trap_reason = "Nested EvalAst exceeded caller/global FuelStack";
                        return false;
                    }
                    out = subr.val;
                    if (enable_lineage_tracking) {
                        uint64_t tc0 = read_thread_cpu_ns();
                        TaintSet et = taint_union(
                            taint_union(hv.taint_ids, arena.extract_reachable_taint(hv.ast_handle)),
                            taint_union(taint_union(xv.taint_ids, fv.taint_ids),
                                        taint_union(subr.consumed_organ_ids, cur_ctrl_taint())));
                        stamp_metavalue_taint(out, arena, et);
                        obs_ns_acc += (read_thread_cpu_ns() - tc0);
                    }
                    return true;
                }
                case MetaOp::AntiUnifyRaw: {
                    MetaValue ha, hb;
                    if (!ev(n.ch[0], ha) || !ev(n.ch[1], hb)) return false;
                    if (ha.kind != MetaValKind::AstHandle || hb.kind != MetaValKind::AstHandle) {
                        res.status = fn_shared::ExecStatus::TrapInvalid;
                        return false;
                    }
                    TaintSet au_t{};
                    if (enable_lineage_tracking) {
                        uint64_t tc0 = read_thread_cpu_ns();
                        au_t = taint_union(taint_union(ha.taint_ids, hb.taint_ids), cur_ctrl_taint());
                        obs_ns_acc += (read_thread_cpu_ns() - tc0);
                    }
                    auto au = arena.anti_unify_raw(ha.ast_handle, hb.ast_handle, fuel, meter, au_t);
                    if (!au.ok) {
                        res.status = fuel.exhausted ? fn_shared::ExecStatus::TrapFuel : fn_shared::ExecStatus::TrapInvalid;
                        return false;
                    }
                    out = MetaValue::make_handle(au.schema_handle);
                    out.taint_ids = au_t;
                    return true;
                }
            }
        }

        fn_shared::AstOp aop = static_cast<fn_shared::AstOp>(n.op);
        if (fn_shared::is_memory_op(aop) && prog.header.dsl_tier == fn_shared::DslTier::Core11) {
            res.status = fn_shared::ExecStatus::TrapTierViolation;
            res.trap_reason = "Memory op forbidden in Core11 tier";
            return false;
        }
        fn_shared::CarrierTag eff_car = n.carrier;
        uint64_t eff_mod = (n.modulus != 0u) ? n.modulus : prog.header.default_modulus;

        switch (aop) {
            case fn_shared::AstOp::Lit: {
                fn_shared::RuntimeVal rv{};
                if (eff_car == fn_shared::CarrierTag::ModM) {
                    if (eff_mod == 0u) { res.status = fn_shared::ExecStatus::TrapInvalidModulus; return false; }
                    rv = fn_shared::RuntimeVal::make_mod(n.imm_i64, eff_mod);
                } else if (eff_car == fn_shared::CarrierTag::ExactRat) {
                    rv = fn_shared::RuntimeVal::make_rat(fn_shared::ExactRat::from_i128(n.imm_i64, 1));
                } else if (eff_car == fn_shared::CarrierTag::IntervalQ64_64) {
                    rv = fn_shared::RuntimeVal::make_iv(fn_shared::IntervalQ64_64::from_i64(n.imm_i64));
                } else {
                    rv = fn_shared::RuntimeVal::make_i128(n.imm_i64);
                }
                out = MetaValue::make_runtime_scalar(rv);
                if (enable_lineage_tracking) {
                    uint64_t tc0 = read_thread_cpu_ns();
                    out.taint_ids = cur_ctrl_taint();
                    obs_ns_acc += (read_thread_cpu_ns() - tc0);
                }
                return true;
            }
            case fn_shared::AstOp::Var: {
                uint8_t sl = n.subop;
                if (sl >= 16u) { res.status = fn_shared::ExecStatus::TrapInvalid; return false; }
                out = slots[sl];
                if (enable_lineage_tracking) {
                    uint64_t tc0 = read_thread_cpu_ns();
                    out.taint_ids = taint_union(out.taint_ids, cur_ctrl_taint());
                    obs_ns_acc += (read_thread_cpu_ns() - tc0);
                }
                return true;
            }
            case fn_shared::AstOp::ArrLoad: {
                MetaValue iv;
                if (!ev(n.ch[0], iv)) return false;
                if (iv.kind != MetaValKind::Scalar) { res.status = fn_shared::ExecStatus::TrapInvalid; return false; }
                __int128 k = iv.scalar.lanes[0];
                __int128 v = (k >= 0 && static_cast<size_t>(k) < arr.size()) ? arr[static_cast<size_t>(k)] : __int128{0};
                out = MetaValue::make_runtime_scalar(fn_shared::RuntimeVal::make_i128(v));
                if (enable_lineage_tracking) {
                    uint64_t tc0 = read_thread_cpu_ns();
                    out.taint_ids = taint_union(iv.taint_ids, cur_ctrl_taint());
                    obs_ns_acc += (read_thread_cpu_ns() - tc0);
                }
                return true;
            }
            case fn_shared::AstOp::Alu2: {
                MetaValue av, bv;
                if (!ev(n.ch[0], av) || !ev(n.ch[1], bv)) return false;
                if (av.kind != MetaValKind::Scalar || bv.kind != MetaValKind::Scalar) {
                    res.status = fn_shared::ExecStatus::TrapInvalid;
                    return false;
                }
                fn_shared::RuntimeVal rv;
                auto st = fn_shared::vm_detail::eval_alu2(
                    static_cast<fn_shared::AluOp>(n.subop), eff_car, eff_mod, av.scalar, bv.scalar, rv);
                if (st != fn_shared::ExecStatus::Ok) { res.status = st; return false; }
                out = MetaValue::make_runtime_scalar(rv);
                if (enable_lineage_tracking) {
                    uint64_t tc0 = read_thread_cpu_ns();
                    out.taint_ids = taint_union(taint_union(av.taint_ids, bv.taint_ids), cur_ctrl_taint());
                    obs_ns_acc += (read_thread_cpu_ns() - tc0);
                }
                return true;
            }
            case fn_shared::AstOp::Let: {
                uint8_t sl = n.subop;
                if (sl >= 16u) { res.status = fn_shared::ExecStatus::TrapInvalid; return false; }
                MetaValue vv;
                if (!ev(n.ch[0], vv)) return false;
                MetaValue prev = slots[sl];
                slots[sl] = vv;
                bool ok = ev(n.ch[1], out);
                slots[sl] = prev;
                return ok;
            }
            case fn_shared::AstOp::Select: {
                MetaValue cv;
                if (!ev(n.ch[0], cv)) return false;
                if (cv.kind != MetaValKind::Scalar) { res.status = fn_shared::ExecStatus::TrapInvalid; return false; }
                const MetaNode& cn = prog.nodes[static_cast<size_t>(n.ch[0])];
                if (enable_lineage_tracking) {
                    uint64_t tc0 = read_thread_cpu_ns();
                    ctrl_taint_stack.push_back(taint_union(cur_ctrl_taint(), cv.taint_ids));
                    obs_ns_acc += (read_thread_cpu_ns() - tc0);
                }
                bool ok = false;
                if (cn.carrier == fn_shared::CarrierTag::IntervalQ64_64 && cv.scalar.lanes[0] == 2) {
                    MetaValue tv, fv;
                    if (ev(n.ch[1], tv) && ev(n.ch[2], fv) &&
                        tv.kind == MetaValKind::Scalar && fv.kind == MetaValKind::Scalar) {
                        auto it = (tv.scalar.carrier == fn_shared::CarrierTag::IntervalQ64_64)
                                      ? tv.scalar.iv
                                      : fn_shared::IntervalQ64_64::from_i128_exact(tv.scalar.lanes[0]);
                        auto ifv = (fv.scalar.carrier == fn_shared::CarrierTag::IntervalQ64_64)
                                       ? fv.scalar.iv
                                       : fn_shared::IntervalQ64_64::from_i128_exact(fv.scalar.lanes[0]);
                        auto joined = fn_shared::IntervalQ64_64::hull_join(it, ifv);
                        if (joined.status != fn_shared::IntervalStatus::Valid) {
                            res.status = fn_shared::ExecStatus::TrapPrecisionExhausted;
                        } else {
                            out = MetaValue::make_runtime_scalar(fn_shared::RuntimeVal::make_iv(joined));
                            if (enable_lineage_tracking) {
                                uint64_t tc0 = read_thread_cpu_ns();
                                out.taint_ids = taint_union(taint_union(tv.taint_ids, fv.taint_ids), cur_ctrl_taint());
                                obs_ns_acc += (read_thread_cpu_ns() - tc0);
                            }
                            ok = true;
                        }
                    } else if (res.status == fn_shared::ExecStatus::Ok) {
                        res.status = fn_shared::ExecStatus::TrapInvalid;
                    }
                } else {
                    ok = ev(cv.scalar.lanes[0] != 0 ? n.ch[1] : n.ch[2], out);
                    if (ok && enable_lineage_tracking) {
                        uint64_t tc0 = read_thread_cpu_ns();
                        stamp_metavalue_taint(out, arena, cur_ctrl_taint());
                        obs_ns_acc += (read_thread_cpu_ns() - tc0);
                    }
                }
                if (enable_lineage_tracking) ctrl_taint_stack.pop_back();
                return ok;
            }
            case fn_shared::AstOp::ForRange: {
                uint8_t ivs = n.subop;
                uint8_t acs = static_cast<uint8_t>(ivs + 1u);
                if (acs >= 16u || n.ch[3] < 0) { res.status = fn_shared::ExecStatus::TrapInvalid; return false; }
                MetaValue lov, hiv, initv;
                if (!ev(n.ch[0], lov) || !ev(n.ch[1], hiv) || !ev(n.ch[2], initv)) return false;
                if (lov.kind != MetaValKind::Scalar || hiv.kind != MetaValKind::Scalar) {
                    res.status = fn_shared::ExecStatus::TrapInvalid;
                    return false;
                }
                __int128 lo = lov.scalar.lanes[0];
                __int128 hi = hiv.scalar.lanes[0];
                MetaValue saved_i = slots[ivs];
                MetaValue saved_a = slots[acs];
                TaintSet bound_t{};
                if (enable_lineage_tracking) {
                    uint64_t tc0 = read_thread_cpu_ns();
                    bound_t = taint_union(taint_union(lov.taint_ids, hiv.taint_ids), cur_ctrl_taint());
                    ctrl_taint_stack.push_back(bound_t);
                    obs_ns_acc += (read_thread_cpu_ns() - tc0);
                }
                MetaValue acc = initv;
                for (__int128 it = lo; it <= hi; ++it) {
                    if (!fuel.can_spend(1)) {
                        slots[ivs] = saved_i;
                        slots[acs] = saved_a;
                        if (enable_lineage_tracking) ctrl_taint_stack.pop_back();
                        fuel.exhausted = true;
                        res.status = fn_shared::ExecStatus::TrapFuel;
                        return false;
                    }
                    MetaValue it_val = MetaValue::make_runtime_scalar(fn_shared::RuntimeVal::make_i128(it));
                    if (enable_lineage_tracking) it_val.taint_ids = bound_t;
                    slots[ivs] = std::move(it_val);
                    slots[acs] = acc;
                    if (!ev(n.ch[3], acc)) {
                        slots[ivs] = saved_i;
                        slots[acs] = saved_a;
                        if (enable_lineage_tracking) ctrl_taint_stack.pop_back();
                        return false;
                    }
                }
                slots[ivs] = saved_i;
                slots[acs] = saved_a;
                if (enable_lineage_tracking) {
                    uint64_t tc0 = read_thread_cpu_ns();
                    ctrl_taint_stack.pop_back();
                    stamp_metavalue_taint(acc, arena, bound_t);
                    obs_ns_acc += (read_thread_cpu_ns() - tc0);
                }
                out = std::move(acc);
                return true;
            }
            case fn_shared::AstOp::WhileLoop: {
                uint8_t acs = n.subop;
                if (acs >= 16u || n.ch[3] < 0) { res.status = fn_shared::ExecStatus::TrapInvalid; return false; }
                MetaValue acc;
                if (!ev(n.ch[1], acc)) return false;
                MetaValue saved_a = slots[acs];
                slots[acs] = acc;

                MetaValue prev_v;
                if (!ev(n.ch[3], prev_v)) { slots[acs] = saved_a; return false; }
                if (prev_v.kind != MetaValKind::Scalar || prev_v.scalar.lanes[0] < 0) {
                    slots[acs] = saved_a;
                    res.status = (prev_v.kind != MetaValKind::Scalar) ? fn_shared::ExecStatus::TrapInvalid : fn_shared::ExecStatus::TrapVariant;
                    return false;
                }

                TaintSet loop_ctrl = cur_ctrl_taint();
                if (enable_lineage_tracking) ctrl_taint_stack.push_back(loop_ctrl);
                while (true) {
                    MetaValue cond;
                    if (!ev(n.ch[0], cond)) {
                        slots[acs] = saved_a;
                        if (enable_lineage_tracking) ctrl_taint_stack.pop_back();
                        return false;
                    }
                    if (cond.kind != MetaValKind::Scalar) {
                        slots[acs] = saved_a;
                        if (enable_lineage_tracking) ctrl_taint_stack.pop_back();
                        res.status = fn_shared::ExecStatus::TrapInvalid;
                        return false;
                    }
                    if (enable_lineage_tracking) {
                        uint64_t tc0 = read_thread_cpu_ns();
                        loop_ctrl = taint_union(loop_ctrl, cond.taint_ids);
                        ctrl_taint_stack.back() = loop_ctrl;
                        obs_ns_acc += (read_thread_cpu_ns() - tc0);
                    }
                    if (cond.scalar.lanes[0] == 0) break;

                    MetaValue nxt;
                    if (!ev(n.ch[2], nxt)) {
                        slots[acs] = saved_a;
                        if (enable_lineage_tracking) ctrl_taint_stack.pop_back();
                        return false;
                    }
                    slots[acs] = nxt;

                    MetaValue cur_v;
                    if (!ev(n.ch[3], cur_v)) {
                        slots[acs] = saved_a;
                        if (enable_lineage_tracking) ctrl_taint_stack.pop_back();
                        return false;
                    }
                    if (cur_v.kind != MetaValKind::Scalar || cur_v.scalar.lanes[0] < 0 || cur_v.scalar.lanes[0] >= prev_v.scalar.lanes[0]) {
                        slots[acs] = saved_a;
                        if (enable_lineage_tracking) ctrl_taint_stack.pop_back();
                        res.status = (cur_v.kind != MetaValKind::Scalar) ? fn_shared::ExecStatus::TrapInvalid : fn_shared::ExecStatus::TrapVariant;
                        return false;
                    }
                    prev_v = cur_v;
                    acc = std::move(nxt);
                }
                slots[acs] = saved_a;
                if (enable_lineage_tracking) {
                    uint64_t tc0 = read_thread_cpu_ns();
                    ctrl_taint_stack.pop_back();
                    stamp_metavalue_taint(acc, arena, loop_ctrl);
                    obs_ns_acc += (read_thread_cpu_ns() - tc0);
                }
                out = std::move(acc);
                return true;
            }
            case fn_shared::AstOp::Tuple: {
                out.kind = MetaValKind::Tuple;
                out.tuple_elems.clear();
                uint8_t ar = n.subop;
                if (ar > 4u) { res.status = fn_shared::ExecStatus::TrapInvalid; return false; }
                for (int c = 0; c < 4; ++c) {
                    if (ar > 0u && static_cast<uint8_t>(c) >= ar) break;
                    if (n.ch[static_cast<size_t>(c)] < 0) {
                        if (ar > 0u) { res.status = fn_shared::ExecStatus::TrapInvalid; return false; }
                        break;
                    }
                    MetaValue evv;
                    if (!ev(n.ch[static_cast<size_t>(c)], evv)) return false;
                    if (enable_lineage_tracking) {
                        uint64_t tc0 = read_thread_cpu_ns();
                        stamp_metavalue_taint(evv, arena, cur_ctrl_taint());
                        obs_ns_acc += (read_thread_cpu_ns() - tc0);
                    }
                    out.tuple_elems.push_back(std::move(evv));
                }
                if (enable_lineage_tracking) {
                    uint64_t tc0 = read_thread_cpu_ns();
                    out.taint_ids = cur_ctrl_taint();
                    obs_ns_acc += (read_thread_cpu_ns() - tc0);
                }
                return true;
            }
            case fn_shared::AstOp::Proj: {
                MetaValue tv;
                if (!ev(n.ch[0], tv)) return false;
                if (tv.kind != MetaValKind::Tuple || n.subop >= tv.tuple_elems.size()) {
                    res.status = fn_shared::ExecStatus::TrapInvalid;
                    return false;
                }
                out = tv.tuple_elems[n.subop];
                if (enable_lineage_tracking) {
                    uint64_t tc0 = read_thread_cpu_ns();
                    stamp_metavalue_taint(out, arena, taint_union(tv.taint_ids, cur_ctrl_taint()));
                    obs_ns_acc += (read_thread_cpu_ns() - tc0);
                }
                return true;
            }
            case fn_shared::AstOp::CallOrgan: {
                if (call_depth >= 32u) { res.status = fn_shared::ExecStatus::TrapFuel; return false; }
                if (n.imm_i64 <= 0) { res.status = fn_shared::ExecStatus::TrapInvalid; return false; }
                uint32_t oid = static_cast<uint32_t>(n.imm_i64);

                const ProgObj* target_prog = nullptr;
                ProgObj converted_k_prog;
                if (prog_organs) {
                    for (const auto& sl : *prog_organs) {
                        if (sl.organ_id == oid) { target_prog = &sl.ast; break; }
                    }
                }
                if (!target_prog) {
                    for (const auto& ko : k_organs) {
                        if (ko.id == oid) {
                            converted_k_prog = from_shared_task_ast(ko.ast);
                            target_prog = &converted_k_prog;
                            break;
                        }
                    }
                }
                if (!target_prog) {
                    res.status = fn_shared::ExecStatus::TrapInvalid;
                    res.trap_reason = "CallOrgan target organ_id not found";
                    return false;
                }
                if (prog.header.prog_kind == ProgKind::TaskProg &&
                    target_prog->header.prog_kind != ProgKind::TaskProg) {
                    res.status = fn_shared::ExecStatus::TrapInvalid;
                    res.trap_reason = "TaskProg forbidden from calling LearnerProg";
                    return false;
                }
                if (call_policy == CallGraphPolicy::FrozenAcyclicDAG && active_call_chain) {
                    if (std::find(active_call_chain->begin(), active_call_chain->end(), oid) != active_call_chain->end()) {
                        res.status = fn_shared::ExecStatus::TrapInvalid;
                        res.trap_reason = "Cyclic CallOrgan forbidden under FrozenAcyclicDAG";
                        return false;
                    }
                }

                std::vector<MetaValue> sub_args;
                if (n.subop == 1u) {
                    // Tuple-unpack argument convention supporting >4 parameters cleanly within 4 child slots
                    for (int c = 0; c < 4; ++c) {
                        if (n.ch[static_cast<size_t>(c)] < 0) continue;
                        MetaValue av;
                        if (!ev(n.ch[static_cast<size_t>(c)], av)) return false;
                        if (av.kind == MetaValKind::Tuple) {
                            for (auto& el : av.tuple_elems) sub_args.push_back(std::move(el));
                        } else {
                            sub_args.push_back(std::move(av));
                        }
                    }
                } else {
                    if (target_prog->header.param_argc > 4u) {
                        res.status = fn_shared::ExecStatus::TrapInvalid;
                        return false;
                    }
                    for (uint8_t k = 0; k < target_prog->header.param_argc; ++k) {
                        if (n.ch[k] < 0) { res.status = fn_shared::ExecStatus::TrapInvalid; return false; }
                        MetaValue av;
                        if (!ev(n.ch[k], av)) return false;
                        sub_args.push_back(std::move(av));
                    }
                }
                if (sub_args.size() != target_prog->header.param_argc) {
                    res.status = fn_shared::ExecStatus::TrapInvalid;
                    return false;
                }

                std::vector<uint32_t> next_chain;
                if (active_call_chain) next_chain = *active_call_chain;
                next_chain.push_back(oid);

                if (!fuel.push_frame(fuel.min_remaining())) {
                    res.status = fn_shared::ExecStatus::TrapFuel;
                    return false;
                }
                MetaExecResult subr = eval_prog_obj(
                    *target_prog, sub_args, arr, k_organs, arena, fuel, meter, env_cb, max_probes,
                    nested_task_mode || (target_prog->header.prog_kind == ProgKind::TaskProg),
                    prog_organs, enable_lineage_tracking, call_policy, call_depth + 1u, &next_chain);
                fuel.pop_frame();
                obs_ns_acc += subr.observer_cpu_ns_spent;

                if (enable_lineage_tracking) {
                    uint64_t tc0 = read_thread_cpu_ns();
                    res.called_organ_ids = taint_union(res.called_organ_ids,
                                                       taint_union(taint_singleton(oid), subr.called_organ_ids));
                    obs_ns_acc += (read_thread_cpu_ns() - tc0);
                }
                if (subr.status != fn_shared::ExecStatus::Ok) {
                    res.status = subr.status;
                    res.trap_reason = subr.trap_reason;
                    return false;
                }
                out = std::move(subr.val);
                if (enable_lineage_tracking) {
                    uint64_t tc0 = read_thread_cpu_ns();
                    TaintSet call_t = taint_union(taint_singleton(oid),
                                                  taint_union(subr.consumed_organ_ids, cur_ctrl_taint()));
                    stamp_metavalue_taint(out, arena, call_t);
                    obs_ns_acc += (read_thread_cpu_ns() - tc0);
                }
                return true;
            }
            case fn_shared::AstOp::AllocBuf: {
                MetaValue lv, initv;
                if (!ev(n.ch[0], lv) || lv.kind != MetaValKind::Scalar) {
                    if (res.status == fn_shared::ExecStatus::Ok) res.status = fn_shared::ExecStatus::TrapInvalid;
                    return false;
                }
                if (n.ch[1] >= 0) {
                    if (!ev(n.ch[1], initv) || initv.kind != MetaValKind::Scalar) {
                        if (res.status == fn_shared::ExecStatus::Ok) res.status = fn_shared::ExecStatus::TrapInvalid;
                        return false;
                    }
                }
                fn_shared::VmExecOptions def_opts{};
                if (lv.scalar.lanes[0] < 0 || lv.scalar.lanes[0] > static_cast<__int128>(def_opts.max_buf_elems)) {
                    res.status = fn_shared::ExecStatus::TrapOutOfBounds;
                    return false;
                }
                size_t req = static_cast<size_t>(lv.scalar.lanes[0]);
                if (total_buf_elems + req > def_opts.max_total_buf_elems) {
                    res.status = fn_shared::ExecStatus::TrapOutOfBounds;
                    return false;
                }
                uint32_t bid = static_cast<uint32_t>(mem_buffers.size());
                mem_buffers.emplace_back(req, initv.scalar.lanes[0]);
                total_buf_elems += req;
                out = MetaValue::make_runtime_scalar(fn_shared::RuntimeVal::make_buf(bid));
                if (enable_lineage_tracking) {
                    uint64_t tc0 = read_thread_cpu_ns();
                    out.taint_ids = taint_union(taint_union(lv.taint_ids, initv.taint_ids), cur_ctrl_taint());
                    obs_ns_acc += (read_thread_cpu_ns() - tc0);
                }
                return true;
            }
            case fn_shared::AstOp::BufLoad: {
                MetaValue bv, iv;
                if (!ev(n.ch[0], bv) || !ev(n.ch[1], iv)) return false;
                if (bv.kind != MetaValKind::Scalar || iv.kind != MetaValKind::Scalar) {
                    res.status = fn_shared::ExecStatus::TrapInvalid;
                    return false;
                }
                __int128 bid = bv.scalar.is_buf ? static_cast<__int128>(bv.scalar.buf_id) : bv.scalar.lanes[0];
                if (bid < 0 || static_cast<size_t>(bid) >= mem_buffers.size()) {
                    res.status = fn_shared::ExecStatus::TrapOutOfBounds;
                    return false;
                }
                const auto& buf = mem_buffers[static_cast<size_t>(bid)];
                if (iv.scalar.lanes[0] < 0 || static_cast<size_t>(iv.scalar.lanes[0]) >= buf.size()) {
                    res.status = fn_shared::ExecStatus::TrapOutOfBounds;
                    return false;
                }
                out = MetaValue::make_runtime_scalar(fn_shared::RuntimeVal::make_i128(buf[static_cast<size_t>(iv.scalar.lanes[0])]));
                if (enable_lineage_tracking) {
                    uint64_t tc0 = read_thread_cpu_ns();
                    out.taint_ids = taint_union(taint_union(bv.taint_ids, iv.taint_ids), cur_ctrl_taint());
                    obs_ns_acc += (read_thread_cpu_ns() - tc0);
                }
                return true;
            }
            case fn_shared::AstOp::Store: {
                MetaValue bv, iv, vv;
                if (!ev(n.ch[0], bv) || !ev(n.ch[1], iv) || !ev(n.ch[2], vv)) return false;
                if (bv.kind != MetaValKind::Scalar || iv.kind != MetaValKind::Scalar || vv.kind != MetaValKind::Scalar) {
                    res.status = fn_shared::ExecStatus::TrapInvalid;
                    return false;
                }
                __int128 bid = bv.scalar.is_buf ? static_cast<__int128>(bv.scalar.buf_id) : bv.scalar.lanes[0];
                if (bid < 0 || static_cast<size_t>(bid) >= mem_buffers.size()) {
                    res.status = fn_shared::ExecStatus::TrapOutOfBounds;
                    return false;
                }
                auto& buf = mem_buffers[static_cast<size_t>(bid)];
                if (iv.scalar.lanes[0] < 0 || static_cast<size_t>(iv.scalar.lanes[0]) >= buf.size()) {
                    res.status = fn_shared::ExecStatus::TrapOutOfBounds;
                    return false;
                }
                buf[static_cast<size_t>(iv.scalar.lanes[0])] = vv.scalar.lanes[0];
                out = vv;
                if (enable_lineage_tracking) {
                    uint64_t tc0 = read_thread_cpu_ns();
                    out.taint_ids = taint_union(taint_union(bv.taint_ids, iv.taint_ids),
                                                taint_union(vv.taint_ids, cur_ctrl_taint()));
                    obs_ns_acc += (read_thread_cpu_ns() - tc0);
                }
                return true;
            }
            case fn_shared::AstOp::BufLen: {
                MetaValue bv;
                if (!ev(n.ch[0], bv)) return false;
                if (bv.kind != MetaValKind::Scalar) {
                    res.status = fn_shared::ExecStatus::TrapInvalid;
                    return false;
                }
                __int128 bid = bv.scalar.is_buf ? static_cast<__int128>(bv.scalar.buf_id) : bv.scalar.lanes[0];
                if (bid < 0 || static_cast<size_t>(bid) >= mem_buffers.size()) {
                    res.status = fn_shared::ExecStatus::TrapOutOfBounds;
                    return false;
                }
                out = MetaValue::make_runtime_scalar(
                    fn_shared::RuntimeVal::make_i128(static_cast<__int128>(mem_buffers[static_cast<size_t>(bid)].size())));
                if (enable_lineage_tracking) {
                    uint64_t tc0 = read_thread_cpu_ns();
                    out.taint_ids = taint_union(bv.taint_ids, cur_ctrl_taint());
                    obs_ns_acc += (read_thread_cpu_ns() - tc0);
                }
                return true;
            }
            default:
                res.status = fn_shared::ExecStatus::TrapInvalid;
                res.trap_reason = "Unsupported op in ProgObj";
                return false;
        }
    };

    MetaValue top;
    if (ev(prog.header.root_idx, top)) {
        if (enable_lineage_tracking) {
            uint64_t tc0 = read_thread_cpu_ns();
            res.consumed_organ_ids = collect_metavalue_consumed_taint(top, arena);
            obs_ns_acc += (read_thread_cpu_ns() - tc0);
        }
        res.val = std::move(top);
    }
    finalize_clocks();
    return res;
}

inline bool verify_task_prog_native_so_parity(
    const ProgObj& prog,
    const std::vector<int64_t>& test_inputs,
    const std::vector<__int128>& arr,
    const std::filesystem::path& scratch_dir,
    std::string& detail_out) {
    bool conv_ok = false;
    fn_shared::AstProgram ast = to_shared_task_ast(prog, conv_ok);
    if (!conv_ok) { detail_out = "not a TaskProg"; return false; }

    fn_shared::SystemState st;
    st.dsl_tier = prog.header.dsl_tier;
    fn_shared::OrganPayload op;
    op.id = 0;
    op.name = "organ_0";
    op.ast = ast;
    op.ast_sha256 = canonical_prog_sha256(prog);
    st.organs.push_back(op);

    std::filesystem::create_directories(scratch_dir);
    auto cpp_path = scratch_dir / "task_parity.cpp";
    auto so_path = scratch_dir / "task_parity.so";

    std::string cpp_code = fn_shared::emit_native_cpp_module(st);
    {
        std::ofstream ofs(cpp_path, std::ios::trunc);
        ofs << cpp_code;
    }
    std::string cmd = "g++ -std=c++20 -O3 -shared -fPIC \"" + cpp_path.string() + "\" -o \"" + so_path.string() + "\" 2>&1";
    if (std::system(cmd.c_str()) != 0) {
        detail_out = "Native .so compile failed";
        return false;
    }
    void* h = ::dlopen(so_path.c_str(), RTLD_NOW);
    if (!h) {
        detail_out = "dlopen failed";
        return false;
    }
    using FnFullPtr = int32_t (*)(
        uint32_t, const fn_shared::FnNativeFullVal*, uint32_t,
        const int64_t*, uint32_t, fn_shared::FnNativeFullVal*);
    auto fn = reinterpret_cast<FnFullPtr>(::dlsym(h, "fn_native_eval_full"));
    if (!fn) {
        ::dlclose(h);
        detail_out = "dlsym fn_native_eval_full failed";
        return false;
    }

    std::vector<int64_t> arr_i64;
    arr_i64.reserve(arr.size());
    for (__int128 v : arr) arr_i64.push_back(static_cast<int64_t>(v));

    MetaHandleArena arena;
    for (int64_t x : test_inputs) {
        FuelStack fs(500000ULL);
        DualLedgerMeter m;
        auto vm_r = eval_prog_obj(prog, {MetaValue::make_scalar(x)}, arr, {}, arena, fs, m);

        fn_shared::FnNativeFullVal arg0{};
        arg0.carrier = static_cast<uint8_t>(prog.header.default_carrier);
        arg0.arity = 1u;
        arg0.modulus = prog.header.default_modulus;
        arg0.lanes[0] = fn_shared::pack_i128_abi(static_cast<__int128>(x));
        fn_shared::FnNativeFullVal out{};
        int32_t so_st = fn(0u, &arg0, 1u, arr_i64.empty() ? nullptr : arr_i64.data(),
                           static_cast<uint32_t>(arr_i64.size()), &out);
        __int128 so_v = fn_shared::unpack_i128_abi(out.lanes[0]);
        if (static_cast<int32_t>(vm_r.status) != so_st || vm_r.val.scalar.lanes[0] != so_v) {
            ::dlclose(h);
            detail_out = "VM vs native .so parity mismatch at x=" + std::to_string(x);
            return false;
        }
    }
    ::dlclose(h);
    detail_out = "native_so_parity=PASS(" + std::to_string(test_inputs.size()) + "_inputs)";
    return true;
}

} // namespace fn_exp4

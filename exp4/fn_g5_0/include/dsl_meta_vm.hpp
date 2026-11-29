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

    bool operator==(const DualLedgerMeter& o) const noexcept = default;
};

// Multi-frame reference-shared FuelStack with mid-execution CPU & wall-clock hard cutoff (P1-02 & P1-03):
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
        // Poll physical CPU & wall deadlines periodically (or on any step >= 64) mid-execution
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

// ---------------------------------------------------------------------------
// P1-04: Exact Canonical Prefix-Free Kraft Encoder/Decoder for ProgObj
// Bit-for-bit aligned with kraft_meta_prefix_free_proof.lean:
//   Header = 1(kind)+32(in_mask)+3(out_port)+4(argc)+4(arity)+2(tier)+2(carrier)+64(mod)+16(root) = 128 bits
//   NodeCount = 16 bits
//   Per MetaNode = 5(op)+5(subop)+2(carrier)+5(slot_u5)+64(mod)+64(imm)+4*8(ch+1) = 177 bits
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

    static MetaValue make_scalar(int64_t v) {
        MetaValue m;
        m.kind = MetaValKind::Scalar;
        m.scalar = fn_shared::RuntimeVal::make_i128(v);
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

    int32_t alloc_prog(const ProgObj& p) {
        if (handles_.size() >= kMaxHandlesPerCall) return -1;
        int32_t id = static_cast<int32_t>(handles_.size());
        handles_.push_back(p);
        return id;
    }

    const ProgObj* get(int32_t h) const noexcept {
        if (h < 0 || static_cast<size_t>(h) >= handles_.size()) return nullptr;
        return &handles_[static_cast<size_t>(h)];
    }

    int64_t ast_inspect(int32_t h, int32_t idx, uint8_t field_id, FuelStack& fuel, DualLedgerMeter& meter) {
        if (meter.ast_meta_ops++, !fuel.spend(1, &meter)) return -1;
        const ProgObj* p = get(h);
        if (!p) return -1;
        if (idx == -1) {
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

    int32_t ast_construct_header(const ProgHeader& hdr, FuelStack& fuel, DualLedgerMeter& meter) {
        ++meter.ast_meta_ops;
        if (!fuel.spend(1, &meter)) return -1;
        ProgObj p;
        p.header = hdr;
        p.header.node_count = 0;
        p.header.root_idx = -1;
        return alloc_prog(p);
    }

    int32_t ast_construct_push(
        int32_t h_base, const MetaNode& nd, FuelStack& fuel, DualLedgerMeter& meter, bool auto_set_root = true) {
        ++meter.ast_meta_ops;
        const ProgObj* base = get(h_base);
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
        return alloc_prog(next);
    }

    int32_t ast_construct_set_root(
        int32_t h_base, int32_t root_idx, FuelStack& fuel, DualLedgerMeter& meter) {
        ++meter.ast_meta_ops;
        const ProgObj* base = get(h_base);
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
        return alloc_prog(next);
    }

    int32_t ast_splice(
        int32_t h_base, int32_t target_idx, int32_t h_sub, FuelStack& fuel, DualLedgerMeter& meter) {
        ++meter.ast_meta_ops;
        const ProgObj* base = get(h_base);
        const ProgObj* sub = get(h_sub);
        if (!base || !sub) return -1;
        if (target_idx < 0 || static_cast<size_t>(target_idx) >= base->nodes.size()) return -1;
        if (sub->header.root_idx < 0 || static_cast<size_t>(sub->header.root_idx) >= sub->nodes.size()) return -1;

        ProgObj next;
        next.header = base->header;
        std::map<int32_t, int32_t> base_map;
        std::map<int32_t, int32_t> sub_map;

        std::function<int32_t(const ProgObj*, int32_t, std::map<int32_t, int32_t>&)> copy_sub =
            [&](const ProgObj* src, int32_t idx, std::map<int32_t, int32_t>& memo) -> int32_t {
            if (!fuel.spend(1, &meter)) return -2;
            ++meter.nodes_copied_or_checked;
            auto it = memo.find(idx);
            if (it != memo.end()) return it->second;
            const MetaNode& sn = src->nodes[static_cast<size_t>(idx)];
            MetaNode dst = sn;
            for (int c = 0; c < 4; ++c) {
                if (sn.ch[static_cast<size_t>(c)] < 0) continue;
                int32_t nc = copy_sub(src, sn.ch[static_cast<size_t>(c)], memo);
                if (nc == -2) return -2;
                dst.ch[static_cast<size_t>(c)] = nc;
            }
            uint32_t cap = (next.header.prog_kind == ProgKind::TaskProg) ? kNTaskMax : kNMetaMax;
            if (next.nodes.size() >= cap) return -2;
            int32_t id = next.add_node(dst);
            memo[idx] = id;
            return id;
        };

        std::function<int32_t(int32_t)> rebuild = [&](int32_t idx) -> int32_t {
            if (!fuel.spend(1, &meter)) return -2;
            ++meter.nodes_copied_or_checked;
            if (idx == target_idx) return copy_sub(sub, sub->header.root_idx, sub_map);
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
            base_map[idx] = id;
            return id;
        };

        int32_t new_root = rebuild(base->header.root_idx);
        if (new_root < 0) return -1;
        next.header.root_idx = new_root;
        std::string err;
        if (!validate_prog_obj(next, &fuel, &meter, &err)) return -1;
        return alloc_prog(next);
    }

    struct AntiUnifyResult {
        int32_t schema_handle{-1};
        std::vector<int32_t> fillers_a{};
        std::vector<int32_t> fillers_b{};
        bool ok{false};
    };

    AntiUnifyResult anti_unify_raw(int32_t h_a, int32_t h_b, FuelStack& fuel, DualLedgerMeter& meter) {
        AntiUnifyResult res;
        ++meter.ast_meta_ops;
        const ProgObj* pa0 = get(h_a);
        const ProgObj* pb0 = get(h_b);
        if (!pa0 || !pb0) return res;
        const ProgObj a_copy = *pa0;
        const ProgObj b_copy = *pb0;
        const ProgObj* pa = &a_copy;
        const ProgObj* pb = &b_copy;
        if (pa->header.root_idx < 0 || pb->header.root_idx < 0) return res;

        ProgObj schema;
        schema.header = pa->header;
        std::map<std::pair<int32_t, int32_t>, int32_t> memo;
        uint8_t next_hole = 0;

        auto extract_subtree = [&](const ProgObj* src, int32_t ridx) -> int32_t {
            ProgObj sub;
            sub.header = src->header;
            std::map<int32_t, int32_t> s_memo;
            std::function<int32_t(int32_t)> cp = [&](int32_t u) -> int32_t {
                if (!fuel.spend(1, &meter)) return -2;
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
                s_memo[u] = id;
                return id;
            };
            int32_t nr = cp(ridx);
            if (nr < 0) return -1;
            sub.header.root_idx = nr;
            return alloc_prog(sub);
        };

        std::function<int32_t(int32_t, int32_t)> lgg = [&](int32_t ia, int32_t ib) -> int32_t {
            if (!fuel.spend(1, &meter)) return -2;
            ++meter.nodes_copied_or_checked;
            auto it = memo.find({ia, ib});
            if (it != memo.end()) return it->second;
            const MetaNode& na = pa->nodes[static_cast<size_t>(ia)];
            const MetaNode& nb = pb->nodes[static_cast<size_t>(ib)];
            bool same_head = (na.op == nb.op && na.subop == nb.subop && na.carrier == nb.carrier &&
                              na.modulus == nb.modulus && na.imm_i64 == nb.imm_i64);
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
                    memo[{ia, ib}] = id;
                    return id;
                }
            }
            if (next_hole >= 16u) return -2;
            MetaNode hole;
            hole.op = static_cast<uint8_t>(fn_shared::AstOp::Var);
            hole.subop = static_cast<uint8_t>(fn_shared::kPatternHoleBase + next_hole++);
            hole.carrier = na.carrier;
            int32_t fa = extract_subtree(pa, ia);
            int32_t fb = extract_subtree(pb, ib);
            if (fa < 0 || fb < 0) return -2;
            res.fillers_a.push_back(fa);
            res.fillers_b.push_back(fb);
            int32_t id = schema.add_node(hole);
            memo[{ia, ib}] = id;
            return id;
        };

        int32_t sr = lgg(pa->header.root_idx, pb->header.root_idx);
        if (sr < 0) return res;
        schema.header.root_idx = sr;
        res.schema_handle = alloc_prog(schema);
        res.ok = (res.schema_handle >= 0);
        return res;
    }

private:
    uint64_t kernel_nonce_;
    std::deque<ProgObj> handles_{};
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
    std::string trap_reason{};
};

using EnvQueryCallback = std::function<bool(const fn_shared::RuntimeVal&, fn_shared::RuntimeVal&)>;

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
    bool nested_task_mode = false) {
    MetaExecResult res;
    uint64_t t0 = meter.vm_ticks;
    uint64_t c0_ns = read_thread_cpu_ns();
    uint64_t w0_ns = read_monotonic_wall_ns();

    auto finalize_clocks = [&]() {
        uint64_t dc = read_thread_cpu_ns() - c0_ns;
        uint64_t dw = read_monotonic_wall_ns() - w0_ns;
        res.ticks_spent = meter.vm_ticks - t0;
        res.cpu_ns_spent = dc;
        res.wall_ns_spent = dw;
        meter.cpu_time_ns += dc;
        meter.wall_clock_ns += dw;
    };

    if (prog.header.prog_kind == ProgKind::TaskProg) {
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
        fn_shared::VmExecOptions opts;
        opts.fuel = fuel.min_remaining();
        auto vr = fn_shared::eval_ast(ast, rparams, arr, k_organs, opts);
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
        finalize_clocks();
        return res;
    }

    std::array<MetaValue, 16> slots{};
    for (size_t i = 0; i < inputs.size() && i < 16; ++i) slots[i] = inputs[i];

    std::function<bool(int32_t, MetaValue&)> ev = [&](int32_t idx, MetaValue& out) -> bool {
        if (!fuel.spend(1, &meter)) {
            res.status = fn_shared::ExecStatus::TrapFuel;
            res.trap_reason = fuel.physical_timeout ? "Mid-execution CPU/wall timeout" : "Fuel exhausted in LearnerProg";
            return false;
        }
        if (idx < 0 || static_cast<size_t>(idx) >= prog.nodes.size()) {
            res.status = fn_shared::ExecStatus::TrapInvalid;
            res.trap_reason = "Invalid node index";
            return false;
        }
        const MetaNode& n = prog.nodes[static_cast<size_t>(idx)];
        if (is_meta_op(n.op)) {
            if (nested_task_mode) {
                res.status = fn_shared::ExecStatus::TrapInvalid;
                res.trap_reason = "Nested TaskProg forbidden from MetaOp";
                return false;
            }
            MetaOp mop = static_cast<MetaOp>(n.op);
            switch (mop) {
                case MetaOp::QueryEnv: {
                    MetaValue capv, xv;
                    if (!ev(n.ch[0], capv) || !ev(n.ch[1], xv)) return false;
                    if (capv.kind != MetaValKind::CapHandle || !arena.verify_env_cap(capv.cap)) {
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
                    out.kind = MetaValKind::Scalar;
                    out.scalar = y;
                    return true;
                }
                case MetaOp::AstInspect: {
                    MetaValue hv, idxv, fv;
                    if (!ev(n.ch[0], hv) || !ev(n.ch[1], idxv) || !ev(n.ch[2], fv)) return false;
                    if (hv.kind != MetaValKind::AstHandle) {
                        res.status = fn_shared::ExecStatus::TrapInvalid;
                        res.trap_reason = "AstInspect requires AstHandle";
                        return false;
                    }
                    int64_t val = arena.ast_inspect(
                        hv.ast_handle, static_cast<int32_t>(idxv.scalar.lanes[0]),
                        static_cast<uint8_t>(fv.scalar.lanes[0]), fuel, meter);
                    out = MetaValue::make_scalar(val);
                    return !fuel.exhausted;
                }
                case MetaOp::AstConstruct: {
                    if (n.subop == 0) {
                        ProgHeader hdr;
                        hdr.prog_kind = (n.imm_i64 != 0) ? ProgKind::LearnerProg : ProgKind::TaskProg;
                        hdr.param_argc = std::max<uint8_t>(1u, static_cast<uint8_t>(n.bound_slot >= 0 ? n.bound_slot : 1));
                        hdr.default_carrier = n.carrier;
                        hdr.default_modulus = n.modulus;
                        int32_t nh = arena.ast_construct_header(hdr, fuel, meter);
                        if (nh < 0) { res.status = fn_shared::ExecStatus::TrapFuel; return false; }
                        out = MetaValue::make_handle(nh);
                        return true;
                    } else {
                        MetaValue basev;
                        if (!ev(n.ch[0], basev) || basev.kind != MetaValKind::AstHandle) {
                            res.status = fn_shared::ExecStatus::TrapInvalid;
                            return false;
                        }
                        int32_t c0 = -1, c1 = -1;
                        if (n.ch[1] >= 0) {
                            MetaValue v1; if (!ev(n.ch[1], v1)) return false;
                            c0 = static_cast<int32_t>(v1.scalar.lanes[0]);
                        }
                        if (n.ch[2] >= 0) {
                            MetaValue v2; if (!ev(n.ch[2], v2)) return false;
                            c1 = static_cast<int32_t>(v2.scalar.lanes[0]);
                        }
                        MetaNode nn;
                        nn.op = static_cast<uint8_t>(n.bound_slot >= 0 ? n.bound_slot : 0);
                        nn.subop = static_cast<uint8_t>(n.subop - 1u);
                        nn.carrier = n.carrier;
                        nn.modulus = n.modulus;
                        nn.imm_i64 = n.imm_i64;
                        nn.ch = {c0, c1, -1, -1};
                        int32_t nh = arena.ast_construct_push(basev.ast_handle, nn, fuel, meter, true);
                        if (nh < 0) {
                            res.status = fuel.exhausted ? fn_shared::ExecStatus::TrapFuel : fn_shared::ExecStatus::TrapInvalid;
                            return false;
                        }
                        out = MetaValue::make_handle(nh);
                        return true;
                    }
                }
                case MetaOp::AstSplice: {
                    MetaValue bv, tidv, sv;
                    if (!ev(n.ch[0], bv) || !ev(n.ch[1], tidv) || !ev(n.ch[2], sv)) return false;
                    if (bv.kind != MetaValKind::AstHandle || sv.kind != MetaValKind::AstHandle) {
                        res.status = fn_shared::ExecStatus::TrapInvalid;
                        return false;
                    }
                    int32_t nh = arena.ast_splice(
                        bv.ast_handle, static_cast<int32_t>(tidv.scalar.lanes[0]), sv.ast_handle, fuel, meter);
                    if (nh < 0) {
                        res.status = fuel.exhausted ? fn_shared::ExecStatus::TrapFuel : fn_shared::ExecStatus::TrapInvalid;
                        return false;
                    }
                    out = MetaValue::make_handle(nh);
                    return true;
                }
                case MetaOp::EvalAst: {
                    MetaValue capv, hv, xv, fv;
                    if (!ev(n.ch[0], capv) || !ev(n.ch[1], hv) || !ev(n.ch[2], xv) || !ev(n.ch[3], fv)) return false;
                    if (capv.kind != MetaValKind::CapHandle || !arena.verify_eval_cap(capv.cap) ||
                        hv.kind != MetaValKind::AstHandle) {
                        res.status = fn_shared::ExecStatus::TrapInvalid;
                        res.trap_reason = "MetaTrap_NoCap or invalid handle on EvalAst";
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
                    std::vector<MetaValue> sub_in{MetaValue::make_scalar(static_cast<int64_t>(xv.scalar.lanes[0]))};
                    MetaExecResult subr = eval_prog_obj(
                        *subp, sub_in, arr, k_organs, arena, fuel, meter, {}, 0,
                        subp->header.prog_kind == ProgKind::TaskProg);
                    fuel.pop_frame();
                    if (subr.status == fn_shared::ExecStatus::TrapFuel || fuel.exhausted) {
                        res.status = fn_shared::ExecStatus::TrapFuel;
                        res.trap_reason = "Nested EvalAst exceeded caller/global FuelStack";
                        return false;
                    }
                    out = subr.val;
                    return true;
                }
                case MetaOp::AntiUnifyRaw: {
                    MetaValue ha, hb;
                    if (!ev(n.ch[0], ha) || !ev(n.ch[1], hb)) return false;
                    if (ha.kind != MetaValKind::AstHandle || hb.kind != MetaValKind::AstHandle) {
                        res.status = fn_shared::ExecStatus::TrapInvalid;
                        return false;
                    }
                    auto au = arena.anti_unify_raw(ha.ast_handle, hb.ast_handle, fuel, meter);
                    if (!au.ok) {
                        res.status = fuel.exhausted ? fn_shared::ExecStatus::TrapFuel : fn_shared::ExecStatus::TrapInvalid;
                        return false;
                    }
                    out = MetaValue::make_handle(au.schema_handle);
                    return true;
                }
            }
        }

        fn_shared::AstOp aop = static_cast<fn_shared::AstOp>(n.op);
        switch (aop) {
            case fn_shared::AstOp::Lit:
                out = MetaValue::make_scalar(n.imm_i64);
                return true;
            case fn_shared::AstOp::Var:
                out = slots[n.subop & 15u];
                return true;
            case fn_shared::AstOp::ArrLoad: {
                MetaValue iv;
                if (!ev(n.ch[0], iv)) return false;
                int64_t k = static_cast<int64_t>(iv.scalar.lanes[0]);
                int64_t v = (k >= 0 && static_cast<size_t>(k) < arr.size()) ? static_cast<int64_t>(arr[static_cast<size_t>(k)]) : 0;
                out = MetaValue::make_scalar(v);
                return true;
            }
            case fn_shared::AstOp::Alu2: {
                MetaValue av, bv;
                if (!ev(n.ch[0], av) || !ev(n.ch[1], bv)) return false;
                fn_shared::RuntimeVal rv;
                auto st = fn_shared::vm_detail::eval_alu2(
                    static_cast<fn_shared::AluOp>(n.subop), n.carrier, n.modulus, av.scalar, bv.scalar, rv);
                if (st != fn_shared::ExecStatus::Ok) { res.status = st; return false; }
                out.kind = MetaValKind::Scalar;
                out.scalar = rv;
                return true;
            }
            case fn_shared::AstOp::Let: {
                MetaValue vv;
                if (!ev(n.ch[0], vv)) return false;
                uint8_t sl = static_cast<uint8_t>(n.subop) & 15u;
                MetaValue prev = slots[sl];
                slots[sl] = vv;
                bool ok = ev(n.ch[1], out);
                slots[sl] = prev;
                return ok;
            }
            case fn_shared::AstOp::Select: {
                MetaValue cv;
                if (!ev(n.ch[0], cv)) return false;
                return ev(cv.scalar.lanes[0] != 0 ? n.ch[1] : n.ch[2], out);
            }
            case fn_shared::AstOp::ForRange: {
                MetaValue lov, hiv, initv;
                if (!ev(n.ch[0], lov) || !ev(n.ch[1], hiv) || !ev(n.ch[2], initv)) return false;
                int64_t lo = static_cast<int64_t>(lov.scalar.lanes[0]);
                int64_t hi = static_cast<int64_t>(hiv.scalar.lanes[0]);
                uint8_t ivs = static_cast<uint8_t>(n.subop) & 15u;
                uint8_t acs = (ivs + 1u) & 15u;
                MetaValue acc = initv;
                for (int64_t it = lo; it <= hi; ++it) {
                    if (!fuel.spend(1, &meter)) { res.status = fn_shared::ExecStatus::TrapFuel; return false; }
                    slots[ivs] = MetaValue::make_scalar(it);
                    slots[acs] = acc;
                    if (!ev(n.ch[3], acc)) return false;
                }
                out = acc;
                return true;
            }
            case fn_shared::AstOp::Tuple: {
                out.kind = MetaValKind::Tuple;
                out.tuple_elems.clear();
                for (int c = 0; c < 4; ++c) {
                    if (n.ch[static_cast<size_t>(c)] < 0) break;
                    MetaValue evv;
                    if (!ev(n.ch[static_cast<size_t>(c)], evv)) return false;
                    out.tuple_elems.push_back(evv);
                }
                return true;
            }
            case fn_shared::AstOp::Proj: {
                MetaValue tv;
                if (!ev(n.ch[0], tv)) return false;
                if (tv.kind == MetaValKind::Tuple && n.subop < tv.tuple_elems.size()) {
                    out = tv.tuple_elems[n.subop];
                    return true;
                }
                out = MetaValue::make_scalar(0);
                return true;
            }
            default:
                res.status = fn_shared::ExecStatus::TrapInvalid;
                res.trap_reason = "Unsupported op in LearnerProg";
                return false;
        }
    };

    MetaValue top;
    if (ev(prog.header.root_idx, top)) {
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

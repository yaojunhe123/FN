#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

extern "C" {
struct FnNativeFullI128 { uint64_t lo; int64_t hi; };
struct FnNativeFullVal {
    uint8_t carrier; uint8_t arity; uint8_t is_rat; uint8_t is_iv; uint64_t modulus;
    FnNativeFullI128 lanes[4]; FnNativeFullI128 rat_num[4]; FnNativeFullI128 rat_den[4];
    FnNativeFullI128 iv_lo[4]; FnNativeFullI128 iv_hi[4];
};
int64_t fn_native_eval(uint32_t organ_id, int64_t x0, int64_t x1, int32_t* st_out);
void fn_native_eval_rat(uint32_t organ_id, int64_t n0, int64_t d0, int64_t n1, int64_t d1,
                        int64_t* num_out, int64_t* den_out, int32_t* st_out);
int32_t fn_native_eval_full(uint32_t organ_id, const FnNativeFullVal* args, uint32_t argc,
                            const int64_t* arr, uint32_t arr_len, FnNativeFullVal* out);
int32_t fn_eval_routed_task_full(uint32_t task_id, const FnNativeFullVal* args, uint32_t argc,
                                 const int64_t* arr, uint32_t arr_len, FnNativeFullVal* out);
uint64_t fn_native_last_ticks();
}

namespace {

constexpr __int128 kI128Min = static_cast<__int128>(static_cast<unsigned __int128>(1) << 127);
constexpr __int128 kI128Max = static_cast<__int128>((static_cast<unsigned __int128>(1) << 127) - 1u);

inline FnNativeFullI128 pack_i128(__int128 x) noexcept {
    unsigned __int128 u = static_cast<unsigned __int128>(x);
    return {static_cast<uint64_t>(u), static_cast<int64_t>(u >> 64)};
}
inline __int128 unpack_i128(FnNativeFullI128 p) noexcept {
    unsigned __int128 u = (static_cast<unsigned __int128>(static_cast<uint64_t>(p.hi)) << 64) | static_cast<unsigned __int128>(p.lo);
    return static_cast<__int128>(u);
}

struct NativeVal {
    uint8_t carrier{0u}; uint8_t arity{1u}; bool is_rat{false}; bool is_iv{false}; uint64_t modulus{0u};
    __int128 lanes[4]{}; __int128 rat_num[4]{}; __int128 rat_den[4]{1,1,1,1};
    __int128 iv_lo[4]{}; __int128 iv_hi[4]{};
};

static thread_local uint64_t g_last_native_ticks = 0u;

struct NativeCtx {
    int32_t status{0}; uint64_t ticks{0}; uint64_t fuel{50000000ULL}; uint32_t depth{0};
    std::array<NativeVal, 16> slots{};
    std::vector<std::vector<__int128>> bufs{};
};

inline bool tick_ok(NativeCtx& c) noexcept { if (++c.ticks > c.fuel) { c.status = 2; return false; } return true; }

inline __int128 ediv_i128(__int128 a, __int128 b, NativeCtx& c) noexcept {
    if (b == 0) return 0;
    if (a == kI128Min && b == -1) { c.status = 1; return 0; }
    __int128 q = a / b; __int128 r = a % b;
    if (r < 0) q += (b > 0) ? -1 : 1;
    return q;
}

inline __int128 emod_i128(__int128 a, __int128 b, NativeCtx& c) noexcept {
    if (b == 0) return 0;
    if (a == kI128Min && b == -1) { c.status = 1; return 0; }
    __int128 r = a % b;
    if (r < 0) r += (b < 0 ? -b : b);
    return r;
}

inline __int128 fshr_i128(__int128 a, __int128 sh) noexcept {
    if (sh <= 0) return a;
    if (sh >= 127) return (a < 0) ? -1 : 0;
    uint32_t s = static_cast<uint32_t>(sh);
    if (a >= 0) return a >> s;
    unsigned __int128 ua = static_cast<unsigned __int128>(-(a + 1)) + 1u;
    unsigned __int128 q = (ua + ((static_cast<unsigned __int128>(1) << s) - 1u)) >> s;
    return (q == 0) ? 0 : (-static_cast<__int128>(q - 1u) - 1);
}

inline __int128 norm_mod(__int128 x, uint64_t m) noexcept {
    __int128 mod = static_cast<__int128>(m);
    __int128 r = x % mod;
    if (r < 0) r += mod;
    return r;
}

inline bool mod_inv(__int128 a, uint64_t m, uint64_t& inv_out) noexcept {
    __int128 t = 0, newt = 1, r = static_cast<__int128>(m), newr = norm_mod(a, m);
    if (newr == 0) return false;
    while (newr != 0) {
        __int128 q = r / newr;
        __int128 nt = t - q * newt; t = newt; newt = nt;
        __int128 nr = r - q * newr; r = newr; newr = nr;
    }
    if (r != 1) return false;
    if (t < 0) t += static_cast<__int128>(m);
    inv_out = static_cast<uint64_t>(t);
    return true;
}

inline unsigned __int128 gcd_u128(unsigned __int128 a, unsigned __int128 b) noexcept {
    while (b != 0u) { unsigned __int128 t = a % b; a = b; b = t; }
    return a;
}

inline NativeVal make_rat_norm(__int128 num, __int128 den, NativeCtx& c) noexcept {
    if (den == 0) { c.status = 7; return {}; }
    if (num == 0) { NativeVal v{}; v.carrier = 2u; v.is_rat = true; v.rat_num[0] = 0; v.rat_den[0] = 1; return v; }
    if (den < 0) {
        if (num == kI128Min || den == kI128Min) { c.status = 1; return {}; }
        num = -num; den = -den;
    }
    unsigned __int128 un = (num < 0) ? (static_cast<unsigned __int128>(-(num + 1)) + 1u) : static_cast<unsigned __int128>(num);
    unsigned __int128 ud = static_cast<unsigned __int128>(den);
    unsigned __int128 g = gcd_u128(un, ud);
    if (g > 1u) { num /= static_cast<__int128>(g); den /= static_cast<__int128>(g); }
    NativeVal v{}; v.carrier = 2u; v.is_rat = true; v.rat_num[0] = num; v.rat_den[0] = den; v.lanes[0] = (num / den);
    return v;
}

inline NativeVal rat_alu(int subop, const NativeVal& a, const NativeVal& b, NativeCtx& c) noexcept {
    __int128 an = a.is_rat ? a.rat_num[0] : a.lanes[0], ad = a.is_rat ? a.rat_den[0] : 1;
    __int128 bn = b.is_rat ? b.rat_num[0] : b.lanes[0], bd = b.is_rat ? b.rat_den[0] : 1;
    if (ad == 0 || bd == 0) { c.status = 7; return {}; }
    if (subop == 0 || subop == 1) {
        __int128 p1 = 0, p2 = 0, den = 0, num = 0;
        __int128 sbn = (subop == 0) ? bn : -bn;
        if (__builtin_mul_overflow(an, bd, &p1) || __builtin_mul_overflow(sbn, ad, &p2) ||
            __builtin_mul_overflow(ad, bd, &den) || __builtin_add_overflow(p1, p2, &num)) { c.status = 1; return {}; }
        return make_rat_norm(num, den, c);
    } else if (subop == 2) {
        __int128 num = 0, den = 0;
        if (__builtin_mul_overflow(an, bn, &num) || __builtin_mul_overflow(ad, bd, &den)) { c.status = 1; return {}; }
        return make_rat_norm(num, den, c);
    } else if (subop == 3) {
        if (bn == 0) { c.status = 7; return {}; }
        __int128 num = 0, den = 0;
        if (__builtin_mul_overflow(an, bd, &num) || __builtin_mul_overflow(ad, bn, &den)) { c.status = 1; return {}; }
        return make_rat_norm(num, den, c);
    } else {
        __int128 lhs = 0, rhs = 0;
        if (__builtin_mul_overflow(an, bd, &lhs) || __builtin_mul_overflow(bn, ad, &rhs)) { c.status = 1; return {}; }
        NativeVal r{};
        if (subop == 8) r.lanes[0] = (lhs < rhs) ? 1 : 0;
        else if (subop == 9) r.lanes[0] = (lhs <= rhs) ? 1 : 0;
        else if (subop == 10) r.lanes[0] = (lhs == rhs) ? 1 : 0;
        else if (subop == 11) r.lanes[0] = (lhs != rhs) ? 1 : 0;
        else c.status = 4;
        return r;
    }
}

inline NativeVal iv_mul(__int128 al, __int128 ah, __int128 bl, __int128 bh, NativeCtx& c) noexcept {
    const __int128 ca[4]{al, al, ah, ah};
    const __int128 cb[4]{bl, bh, bl, bh};
    __int128 olo = kI128Max, ohi = kI128Min;
    for (int i = 0; i < 4; ++i) {
        __int128 a = ca[i], b = cb[i];
        if (a == 0 || b == 0) { if (0 < olo) olo = 0; if (0 > ohi) ohi = 0; continue; }
        bool neg = ((a < 0) != (b < 0));
        unsigned __int128 ua = (a < 0) ? (static_cast<unsigned __int128>(-(a + 1)) + 1u) : static_cast<unsigned __int128>(a);
        unsigned __int128 ub = (b < 0) ? (static_cast<unsigned __int128>(-(b + 1)) + 1u) : static_cast<unsigned __int128>(b);
        uint64_t a0 = static_cast<uint64_t>(ua), a1 = static_cast<uint64_t>(ua >> 64);
        uint64_t b0 = static_cast<uint64_t>(ub), b1 = static_cast<uint64_t>(ub >> 64);
        unsigned __int128 p00 = static_cast<unsigned __int128>(a0) * b0;
        unsigned __int128 p01 = static_cast<unsigned __int128>(a0) * b1;
        unsigned __int128 p10 = static_cast<unsigned __int128>(a1) * b0;
        unsigned __int128 p11 = static_cast<unsigned __int128>(a1) * b1;
        uint64_t l0 = static_cast<uint64_t>(p00);
        unsigned __int128 col1 = (p00 >> 64) + static_cast<uint64_t>(p01) + static_cast<uint64_t>(p10);
        uint64_t l1 = static_cast<uint64_t>(col1);
        unsigned __int128 col2 = (col1 >> 64) + (p01 >> 64) + (p10 >> 64) + static_cast<uint64_t>(p11);
        uint64_t l2 = static_cast<uint64_t>(col2);
        unsigned __int128 col3 = (col2 >> 64) + (p11 >> 64);
        if (static_cast<uint64_t>(col3) != 0) { c.status = 9; return {}; }
        unsigned __int128 mq = (static_cast<unsigned __int128>(l2) << 64) | l1;
        static constexpr unsigned __int128 kMP = (static_cast<unsigned __int128>(0x7FFFFFFFFFFFFFFFULL) << 64) | 0xFFFFFFFFFFFFFFFFULL;
        static constexpr unsigned __int128 kMN = static_cast<unsigned __int128>(1) << 127;
        __int128 fl = 0, cl = 0;
        if (!neg) {
            if (mq > kMP) { c.status = 9; return {}; }
            fl = static_cast<__int128>(mq);
            unsigned __int128 mqc = (l0 != 0) ? (mq + 1u) : mq;
            if ((l0 != 0 && mqc == 0) || mqc > kMP) { c.status = 9; return {}; }
            cl = static_cast<__int128>(mqc);
        } else {
            unsigned __int128 mqf = (l0 != 0) ? (mq + 1u) : mq;
            if ((l0 != 0 && mqf == 0) || mqf > kMN || mq > kMN) { c.status = 9; return {}; }
            fl = (mqf == 0) ? 0 : (-static_cast<__int128>(mqf - 1u) - 1);
            cl = (mq == 0) ? 0 : (-static_cast<__int128>(mq - 1u) - 1);
        }
        if (fl < olo) olo = fl;
        if (cl > ohi) ohi = cl;
    }
    NativeVal out{}; out.carrier = 3u; out.is_iv = true; out.iv_lo[0] = olo; out.iv_hi[0] = ohi;
    return out;
}

static NativeVal eval_organ_dispatch(NativeCtx& ctx, uint32_t oid, const NativeVal* args, size_t argc, const __int128* arr, size_t arr_len);

static NativeVal eval_organ_10000(NativeCtx& ctx, const NativeVal* args, size_t argc, const __int128* arr, size_t arr_len) {
    (void)args; (void)argc; (void)arr; (void)arr_len;
    auto fn = [&](auto& self, int32_t nid) -> NativeVal {
        if (ctx.status != 0) return {};
        if (!tick_ok(ctx)) return {};
        switch (nid) {
        case 0: {
            if (0u < argc) return args[0u];
            return ctx.slots[0u];
        }
        case 1: {
            if (1u < argc) return args[1u];
            return ctx.slots[1u];
        }
        case 2: {
            NativeVal v{}; v.carrier = 1u; v.modulus = 1000000007ULL; v.lanes[0] = norm_mod(static_cast<__int128>(3LL), 1000000007ULL); return v;
        }
        case 3: {
            NativeVal v{}; v.carrier = 1u; v.modulus = 1000000007ULL; v.lanes[0] = norm_mod(static_cast<__int128>(3LL), 1000000007ULL); return v;
        }
        case 4: {
            NativeVal v{}; v.carrier = 1u; v.modulus = 1000000007ULL; v.lanes[0] = norm_mod(static_cast<__int128>(3LL), 1000000007ULL); return v;
        }
        case 5: {
            NativeVal a = self(self, 0);
            NativeVal b = self(self, 2);
            if (ctx.status != 0) return {};
            NativeVal r{};
            __int128 na = norm_mod(a.lanes[0], 1000000007ULL);
            __int128 nb = norm_mod(b.lanes[0], 1000000007ULL);
            r.carrier = 1u; r.modulus = 1000000007ULL; r.lanes[0] = static_cast<__int128>((static_cast<unsigned __int128>(na) * static_cast<unsigned __int128>(nb)) % 1000000007ULL);
            return r;
        }
        case 6: {
            NativeVal a = self(self, 1);
            NativeVal b = self(self, 3);
            if (ctx.status != 0) return {};
            NativeVal r{};
            __int128 na = norm_mod(a.lanes[0], 1000000007ULL);
            __int128 nb = norm_mod(b.lanes[0], 1000000007ULL);
            r.carrier = 1u; r.modulus = 1000000007ULL; r.lanes[0] = static_cast<__int128>((static_cast<unsigned __int128>(na) * static_cast<unsigned __int128>(nb)) % 1000000007ULL);
            return r;
        }
        case 7: {
            NativeVal a = self(self, 6);
            NativeVal b = self(self, 4);
            if (ctx.status != 0) return {};
            NativeVal r{};
            __int128 na = norm_mod(a.lanes[0], 1000000007ULL);
            __int128 nb = norm_mod(b.lanes[0], 1000000007ULL);
            r.carrier = 1u; r.modulus = 1000000007ULL; r.lanes[0] = (na + nb) % 1000000007ULL;
            return r;
        }
        case 8: {
            NativeVal t{}; t.carrier = 1u; t.modulus = 1000000007ULL; t.arity = 2u; t.is_rat = (t.carrier == 2u); t.is_iv = (t.carrier == 3u);
            { NativeVal ek = self(self, 5); if (ctx.status != 0) return {}; t.lanes[0] = ek.lanes[0]; t.rat_num[0] = ek.is_rat ? ek.rat_num[0] : ek.lanes[0]; t.rat_den[0] = ek.is_rat ? ek.rat_den[0] : 1; t.iv_lo[0] = ek.is_iv ? ek.iv_lo[0] : (ek.lanes[0] << 64); t.iv_hi[0] = ek.is_iv ? ek.iv_hi[0] : (ek.lanes[0] << 64); }
            { NativeVal ek = self(self, 7); if (ctx.status != 0) return {}; t.lanes[1] = ek.lanes[0]; t.rat_num[1] = ek.is_rat ? ek.rat_num[0] : ek.lanes[0]; t.rat_den[1] = ek.is_rat ? ek.rat_den[0] : 1; t.iv_lo[1] = ek.is_iv ? ek.iv_lo[0] : (ek.lanes[0] << 64); t.iv_hi[1] = ek.is_iv ? ek.iv_hi[0] : (ek.lanes[0] << 64); }
            return t;
        }
        default: ctx.status = 4; return {};
        }
    };
    return fn(fn, 8);
}

static NativeVal eval_organ_10001(NativeCtx& ctx, const NativeVal* args, size_t argc, const __int128* arr, size_t arr_len) {
    (void)args; (void)argc; (void)arr; (void)arr_len;
    auto fn = [&](auto& self, int32_t nid) -> NativeVal {
        if (ctx.status != 0) return {};
        if (!tick_ok(ctx)) return {};
        switch (nid) {
        case 0: {
            if (0u < argc) return args[0u];
            return ctx.slots[0u];
        }
        case 1: {
            if (1u < argc) return args[1u];
            return ctx.slots[1u];
        }
        case 2: {
            NativeVal v{}; v.carrier = 2u; v.is_rat = true; v.rat_num[0] = static_cast<__int128>(5LL); v.rat_den[0] = 1; v.lanes[0] = v.rat_num[0]; return v;
        }
        case 3: {
            NativeVal v{}; v.carrier = 2u; v.is_rat = true; v.rat_num[0] = static_cast<__int128>(5LL); v.rat_den[0] = 1; v.lanes[0] = v.rat_num[0]; return v;
        }
        case 4: {
            NativeVal v{}; v.carrier = 2u; v.is_rat = true; v.rat_num[0] = static_cast<__int128>(7LL); v.rat_den[0] = 1; v.lanes[0] = v.rat_num[0]; return v;
        }
        case 5: {
            NativeVal a = self(self, 0);
            NativeVal b = self(self, 2);
            if (ctx.status != 0) return {};
            return rat_alu(2, a, b, ctx);
        }
        case 6: {
            NativeVal a = self(self, 1);
            NativeVal b = self(self, 3);
            if (ctx.status != 0) return {};
            return rat_alu(2, a, b, ctx);
        }
        case 7: {
            NativeVal a = self(self, 6);
            NativeVal b = self(self, 4);
            if (ctx.status != 0) return {};
            return rat_alu(0, a, b, ctx);
        }
        case 8: {
            NativeVal t{}; t.carrier = 2u; t.modulus = 0ULL; t.arity = 2u; t.is_rat = (t.carrier == 2u); t.is_iv = (t.carrier == 3u);
            { NativeVal ek = self(self, 5); if (ctx.status != 0) return {}; t.lanes[0] = ek.lanes[0]; t.rat_num[0] = ek.is_rat ? ek.rat_num[0] : ek.lanes[0]; t.rat_den[0] = ek.is_rat ? ek.rat_den[0] : 1; t.iv_lo[0] = ek.is_iv ? ek.iv_lo[0] : (ek.lanes[0] << 64); t.iv_hi[0] = ek.is_iv ? ek.iv_hi[0] : (ek.lanes[0] << 64); }
            { NativeVal ek = self(self, 7); if (ctx.status != 0) return {}; t.lanes[1] = ek.lanes[0]; t.rat_num[1] = ek.is_rat ? ek.rat_num[0] : ek.lanes[0]; t.rat_den[1] = ek.is_rat ? ek.rat_den[0] : 1; t.iv_lo[1] = ek.is_iv ? ek.iv_lo[0] : (ek.lanes[0] << 64); t.iv_hi[1] = ek.is_iv ? ek.iv_hi[0] : (ek.lanes[0] << 64); }
            return t;
        }
        default: ctx.status = 4; return {};
        }
    };
    return fn(fn, 8);
}

static NativeVal eval_organ_10005(NativeCtx& ctx, const NativeVal* args, size_t argc, const __int128* arr, size_t arr_len) {
    (void)args; (void)argc; (void)arr; (void)arr_len;
    auto fn = [&](auto& self, int32_t nid) -> NativeVal {
        if (ctx.status != 0) return {};
        if (!tick_ok(ctx)) return {};
        switch (nid) {
        case 0: {
            if (0u < argc) return args[0u];
            return ctx.slots[0u];
        }
        case 1: {
            if (1u < argc) return args[1u];
            return ctx.slots[1u];
        }
        case 2: {
            if (2u < argc) return args[2u];
            return ctx.slots[2u];
        }
        case 3: {
            if (3u < argc) return args[3u];
            return ctx.slots[3u];
        }
        case 4: {
            NativeVal a = self(self, 0);
            NativeVal b = self(self, 2);
            if (ctx.status != 0) return {};
            NativeVal r{};
            __int128 na = norm_mod(a.lanes[0], 998244353ULL);
            __int128 nb = norm_mod(b.lanes[0], 998244353ULL);
            r.carrier = 1u; r.modulus = 998244353ULL; r.lanes[0] = static_cast<__int128>((static_cast<unsigned __int128>(na) * static_cast<unsigned __int128>(nb)) % 998244353ULL);
            return r;
        }
        case 5: {
            NativeVal a = self(self, 0);
            NativeVal b = self(self, 3);
            if (ctx.status != 0) return {};
            NativeVal r{};
            __int128 na = norm_mod(a.lanes[0], 998244353ULL);
            __int128 nb = norm_mod(b.lanes[0], 998244353ULL);
            r.carrier = 1u; r.modulus = 998244353ULL; r.lanes[0] = static_cast<__int128>((static_cast<unsigned __int128>(na) * static_cast<unsigned __int128>(nb)) % 998244353ULL);
            return r;
        }
        case 6: {
            NativeVal a = self(self, 5);
            NativeVal b = self(self, 1);
            if (ctx.status != 0) return {};
            NativeVal r{};
            __int128 na = norm_mod(a.lanes[0], 998244353ULL);
            __int128 nb = norm_mod(b.lanes[0], 998244353ULL);
            r.carrier = 1u; r.modulus = 998244353ULL; r.lanes[0] = (na + nb) % 998244353ULL;
            return r;
        }
        case 7: {
            NativeVal t{}; t.carrier = 1u; t.modulus = 998244353ULL; t.arity = 2u; t.is_rat = (t.carrier == 2u); t.is_iv = (t.carrier == 3u);
            { NativeVal ek = self(self, 4); if (ctx.status != 0) return {}; t.lanes[0] = ek.lanes[0]; t.rat_num[0] = ek.is_rat ? ek.rat_num[0] : ek.lanes[0]; t.rat_den[0] = ek.is_rat ? ek.rat_den[0] : 1; t.iv_lo[0] = ek.is_iv ? ek.iv_lo[0] : (ek.lanes[0] << 64); t.iv_hi[0] = ek.is_iv ? ek.iv_hi[0] : (ek.lanes[0] << 64); }
            { NativeVal ek = self(self, 6); if (ctx.status != 0) return {}; t.lanes[1] = ek.lanes[0]; t.rat_num[1] = ek.is_rat ? ek.rat_num[0] : ek.lanes[0]; t.rat_den[1] = ek.is_rat ? ek.rat_den[0] : 1; t.iv_lo[1] = ek.is_iv ? ek.iv_lo[0] : (ek.lanes[0] << 64); t.iv_hi[1] = ek.is_iv ? ek.iv_hi[0] : (ek.lanes[0] << 64); }
            return t;
        }
        default: ctx.status = 4; return {};
        }
    };
    return fn(fn, 7);
}

static NativeVal eval_organ_10003(NativeCtx& ctx, const NativeVal* args, size_t argc, const __int128* arr, size_t arr_len) {
    (void)args; (void)argc; (void)arr; (void)arr_len;
    auto fn = [&](auto& self, int32_t nid) -> NativeVal {
        if (ctx.status != 0) return {};
        if (!tick_ok(ctx)) return {};
        switch (nid) {
        case 0: {
            if (0u < argc) return args[0u];
            return ctx.slots[0u];
        }
        case 1: {
            NativeVal v{}; v.carrier = 1u; v.modulus = 998244353ULL; v.lanes[0] = norm_mod(static_cast<__int128>(13LL), 998244353ULL); return v;
        }
        case 2: {
            NativeVal a = self(self, 0);
            NativeVal b = self(self, 1);
            if (ctx.status != 0) return {};
            NativeVal r{};
            __int128 na = norm_mod(a.lanes[0], 998244353ULL);
            __int128 nb = norm_mod(b.lanes[0], 998244353ULL);
            r.carrier = 1u; r.modulus = 998244353ULL; r.lanes[0] = static_cast<__int128>((static_cast<unsigned __int128>(na) * static_cast<unsigned __int128>(nb)) % 998244353ULL);
            return r;
        }
        case 3: {
            if (1u < argc) return args[1u];
            return ctx.slots[1u];
        }
        case 4: {
            NativeVal v{}; v.carrier = 1u; v.modulus = 998244353ULL; v.lanes[0] = norm_mod(static_cast<__int128>(13LL), 998244353ULL); return v;
        }
        case 5: {
            NativeVal a = self(self, 3);
            NativeVal b = self(self, 4);
            if (ctx.status != 0) return {};
            NativeVal r{};
            __int128 na = norm_mod(a.lanes[0], 998244353ULL);
            __int128 nb = norm_mod(b.lanes[0], 998244353ULL);
            r.carrier = 1u; r.modulus = 998244353ULL; r.lanes[0] = static_cast<__int128>((static_cast<unsigned __int128>(na) * static_cast<unsigned __int128>(nb)) % 998244353ULL);
            return r;
        }
        case 6: {
            NativeVal v{}; v.carrier = 1u; v.modulus = 998244353ULL; v.lanes[0] = norm_mod(static_cast<__int128>(11LL), 998244353ULL); return v;
        }
        case 7: {
            NativeVal a = self(self, 5);
            NativeVal b = self(self, 6);
            if (ctx.status != 0) return {};
            NativeVal r{};
            __int128 na = norm_mod(a.lanes[0], 998244353ULL);
            __int128 nb = norm_mod(b.lanes[0], 998244353ULL);
            r.carrier = 1u; r.modulus = 998244353ULL; r.lanes[0] = (na + nb) % 998244353ULL;
            return r;
        }
        case 8: {
            NativeVal t{}; t.carrier = 1u; t.modulus = 998244353ULL; t.arity = 2u; t.is_rat = (t.carrier == 2u); t.is_iv = (t.carrier == 3u);
            { NativeVal ek = self(self, 2); if (ctx.status != 0) return {}; t.lanes[0] = ek.lanes[0]; t.rat_num[0] = ek.is_rat ? ek.rat_num[0] : ek.lanes[0]; t.rat_den[0] = ek.is_rat ? ek.rat_den[0] : 1; t.iv_lo[0] = ek.is_iv ? ek.iv_lo[0] : (ek.lanes[0] << 64); t.iv_hi[0] = ek.is_iv ? ek.iv_hi[0] : (ek.lanes[0] << 64); }
            { NativeVal ek = self(self, 7); if (ctx.status != 0) return {}; t.lanes[1] = ek.lanes[0]; t.rat_num[1] = ek.is_rat ? ek.rat_num[0] : ek.lanes[0]; t.rat_den[1] = ek.is_rat ? ek.rat_den[0] : 1; t.iv_lo[1] = ek.is_iv ? ek.iv_lo[0] : (ek.lanes[0] << 64); t.iv_hi[1] = ek.is_iv ? ek.iv_hi[0] : (ek.lanes[0] << 64); }
            return t;
        }
        default: ctx.status = 4; return {};
        }
    };
    return fn(fn, 8);
}

static NativeVal eval_organ_10006(NativeCtx& ctx, const NativeVal* args, size_t argc, const __int128* arr, size_t arr_len) {
    (void)args; (void)argc; (void)arr; (void)arr_len;
    auto fn = [&](auto& self, int32_t nid) -> NativeVal {
        if (ctx.status != 0) return {};
        if (!tick_ok(ctx)) return {};
        switch (nid) {
        case 0: {
            if (0u < argc) return args[0u];
            return ctx.slots[0u];
        }
        case 1: {
            if (1u < argc) return args[1u];
            return ctx.slots[1u];
        }
        case 2: {
            NativeVal v{}; v.lanes[0] = static_cast<__int128>(1LL); return v;
        }
        case 3: {
            NativeVal v{}; v.lanes[0] = static_cast<__int128>(2LL); return v;
        }
        case 4: {
            NativeVal a = self(self, 0);
            NativeVal b = self(self, 2);
            if (ctx.status != 0) return {};
            NativeVal r{};
            if (__builtin_add_overflow(a.lanes[0], b.lanes[0], &r.lanes[0])) { ctx.status = 1; return {}; } return r;
        }
        case 5: {
            NativeVal a = self(self, 1);
            NativeVal b = self(self, 2);
            if (ctx.status != 0) return {};
            NativeVal r{};
            if (__builtin_add_overflow(a.lanes[0], b.lanes[0], &r.lanes[0])) { ctx.status = 1; return {}; } return r;
        }
        case 6: {
            NativeVal a = self(self, 1);
            NativeVal b = self(self, 3);
            if (ctx.status != 0) return {};
            NativeVal r{};
            if (__builtin_add_overflow(a.lanes[0], b.lanes[0], &r.lanes[0])) { ctx.status = 1; return {}; } return r;
        }
        case 7: {
            NativeVal a = self(self, 0);
            NativeVal b = self(self, 1);
            if (ctx.status != 0) return {};
            NativeVal r{};
            r.lanes[0] = (a.lanes[0] == b.lanes[0]) ? 1 : 0; return r;
        }
        case 8: {
            NativeVal a = self(self, 0);
            NativeVal b = self(self, 1);
            if (ctx.status != 0) return {};
            NativeVal r{};
            r.lanes[0] = (a.lanes[0] < b.lanes[0]) ? 1 : 0; return r;
        }
        case 9: {
            NativeVal t{}; t.carrier = 0u; t.modulus = 0ULL; t.arity = 2u; t.is_rat = (t.carrier == 2u); t.is_iv = (t.carrier == 3u);
            { NativeVal ek = self(self, 4); if (ctx.status != 0) return {}; t.lanes[0] = ek.lanes[0]; t.rat_num[0] = ek.is_rat ? ek.rat_num[0] : ek.lanes[0]; t.rat_den[0] = ek.is_rat ? ek.rat_den[0] : 1; t.iv_lo[0] = ek.is_iv ? ek.iv_lo[0] : (ek.lanes[0] << 64); t.iv_hi[0] = ek.is_iv ? ek.iv_hi[0] : (ek.lanes[0] << 64); }
            { NativeVal ek = self(self, 6); if (ctx.status != 0) return {}; t.lanes[1] = ek.lanes[0]; t.rat_num[1] = ek.is_rat ? ek.rat_num[0] : ek.lanes[0]; t.rat_den[1] = ek.is_rat ? ek.rat_den[0] : 1; t.iv_lo[1] = ek.is_iv ? ek.iv_lo[0] : (ek.lanes[0] << 64); t.iv_hi[1] = ek.is_iv ? ek.iv_hi[0] : (ek.lanes[0] << 64); }
            return t;
        }
        case 10: {
            NativeVal t{}; t.carrier = 0u; t.modulus = 0ULL; t.arity = 2u; t.is_rat = (t.carrier == 2u); t.is_iv = (t.carrier == 3u);
            { NativeVal ek = self(self, 4); if (ctx.status != 0) return {}; t.lanes[0] = ek.lanes[0]; t.rat_num[0] = ek.is_rat ? ek.rat_num[0] : ek.lanes[0]; t.rat_den[0] = ek.is_rat ? ek.rat_den[0] : 1; t.iv_lo[0] = ek.is_iv ? ek.iv_lo[0] : (ek.lanes[0] << 64); t.iv_hi[0] = ek.is_iv ? ek.iv_hi[0] : (ek.lanes[0] << 64); }
            { NativeVal ek = self(self, 1); if (ctx.status != 0) return {}; t.lanes[1] = ek.lanes[0]; t.rat_num[1] = ek.is_rat ? ek.rat_num[0] : ek.lanes[0]; t.rat_den[1] = ek.is_rat ? ek.rat_den[0] : 1; t.iv_lo[1] = ek.is_iv ? ek.iv_lo[0] : (ek.lanes[0] << 64); t.iv_hi[1] = ek.is_iv ? ek.iv_hi[0] : (ek.lanes[0] << 64); }
            return t;
        }
        case 11: {
            NativeVal t{}; t.carrier = 0u; t.modulus = 0ULL; t.arity = 2u; t.is_rat = (t.carrier == 2u); t.is_iv = (t.carrier == 3u);
            { NativeVal ek = self(self, 0); if (ctx.status != 0) return {}; t.lanes[0] = ek.lanes[0]; t.rat_num[0] = ek.is_rat ? ek.rat_num[0] : ek.lanes[0]; t.rat_den[0] = ek.is_rat ? ek.rat_den[0] : 1; t.iv_lo[0] = ek.is_iv ? ek.iv_lo[0] : (ek.lanes[0] << 64); t.iv_hi[0] = ek.is_iv ? ek.iv_hi[0] : (ek.lanes[0] << 64); }
            { NativeVal ek = self(self, 5); if (ctx.status != 0) return {}; t.lanes[1] = ek.lanes[0]; t.rat_num[1] = ek.is_rat ? ek.rat_num[0] : ek.lanes[0]; t.rat_den[1] = ek.is_rat ? ek.rat_den[0] : 1; t.iv_lo[1] = ek.is_iv ? ek.iv_lo[0] : (ek.lanes[0] << 64); t.iv_hi[1] = ek.is_iv ? ek.iv_hi[0] : (ek.lanes[0] << 64); }
            return t;
        }
        case 12: {
            NativeVal c = self(self, 8); if (ctx.status != 0) return {};
            return (c.lanes[0] != 0) ? self(self, 10) : self(self, 11);
        }
        case 13: {
            NativeVal c = self(self, 7); if (ctx.status != 0) return {};
            return (c.lanes[0] != 0) ? self(self, 9) : self(self, 12);
        }
        default: ctx.status = 4; return {};
        }
    };
    return fn(fn, 13);
}

static NativeVal eval_organ_10007(NativeCtx& ctx, const NativeVal* args, size_t argc, const __int128* arr, size_t arr_len) {
    (void)args; (void)argc; (void)arr; (void)arr_len;
    auto fn = [&](auto& self, int32_t nid) -> NativeVal {
        if (ctx.status != 0) return {};
        if (!tick_ok(ctx)) return {};
        switch (nid) {
        case 0: {
            if (0u < argc) return args[0u];
            return ctx.slots[0u];
        }
        case 1: {
            if (1u < argc) return args[1u];
            return ctx.slots[1u];
        }
        case 2: {
            NativeVal a = self(self, 0);
            NativeVal b = self(self, 1);
            if (ctx.status != 0) return {};
            NativeVal r{};
            r.lanes[0] = (a.lanes[0] <= b.lanes[0]) ? 1 : 0; return r;
        }
        case 3: {
            NativeVal a = self(self, 1);
            NativeVal b = self(self, 0);
            if (ctx.status != 0) return {};
            NativeVal r{};
            if (__builtin_sub_overflow(a.lanes[0], b.lanes[0], &r.lanes[0])) { ctx.status = 1; return {}; } return r;
        }
        case 4: {
            NativeVal a = self(self, 0);
            NativeVal b = self(self, 1);
            if (ctx.status != 0) return {};
            NativeVal r{};
            if (__builtin_sub_overflow(a.lanes[0], b.lanes[0], &r.lanes[0])) { ctx.status = 1; return {}; } return r;
        }
        case 5: {
            NativeVal t{}; t.carrier = 0u; t.modulus = 0ULL; t.arity = 2u; t.is_rat = (t.carrier == 2u); t.is_iv = (t.carrier == 3u);
            { NativeVal ek = self(self, 0); if (ctx.status != 0) return {}; t.lanes[0] = ek.lanes[0]; t.rat_num[0] = ek.is_rat ? ek.rat_num[0] : ek.lanes[0]; t.rat_den[0] = ek.is_rat ? ek.rat_den[0] : 1; t.iv_lo[0] = ek.is_iv ? ek.iv_lo[0] : (ek.lanes[0] << 64); t.iv_hi[0] = ek.is_iv ? ek.iv_hi[0] : (ek.lanes[0] << 64); }
            { NativeVal ek = self(self, 3); if (ctx.status != 0) return {}; t.lanes[1] = ek.lanes[0]; t.rat_num[1] = ek.is_rat ? ek.rat_num[0] : ek.lanes[0]; t.rat_den[1] = ek.is_rat ? ek.rat_den[0] : 1; t.iv_lo[1] = ek.is_iv ? ek.iv_lo[0] : (ek.lanes[0] << 64); t.iv_hi[1] = ek.is_iv ? ek.iv_hi[0] : (ek.lanes[0] << 64); }
            return t;
        }
        case 6: {
            NativeVal t{}; t.carrier = 0u; t.modulus = 0ULL; t.arity = 2u; t.is_rat = (t.carrier == 2u); t.is_iv = (t.carrier == 3u);
            { NativeVal ek = self(self, 1); if (ctx.status != 0) return {}; t.lanes[0] = ek.lanes[0]; t.rat_num[0] = ek.is_rat ? ek.rat_num[0] : ek.lanes[0]; t.rat_den[0] = ek.is_rat ? ek.rat_den[0] : 1; t.iv_lo[0] = ek.is_iv ? ek.iv_lo[0] : (ek.lanes[0] << 64); t.iv_hi[0] = ek.is_iv ? ek.iv_hi[0] : (ek.lanes[0] << 64); }
            { NativeVal ek = self(self, 4); if (ctx.status != 0) return {}; t.lanes[1] = ek.lanes[0]; t.rat_num[1] = ek.is_rat ? ek.rat_num[0] : ek.lanes[0]; t.rat_den[1] = ek.is_rat ? ek.rat_den[0] : 1; t.iv_lo[1] = ek.is_iv ? ek.iv_lo[0] : (ek.lanes[0] << 64); t.iv_hi[1] = ek.is_iv ? ek.iv_hi[0] : (ek.lanes[0] << 64); }
            return t;
        }
        case 7: {
            NativeVal c = self(self, 2); if (ctx.status != 0) return {};
            return (c.lanes[0] != 0) ? self(self, 5) : self(self, 6);
        }
        default: ctx.status = 4; return {};
        }
    };
    return fn(fn, 7);
}

static NativeVal eval_organ_10008(NativeCtx& ctx, const NativeVal* args, size_t argc, const __int128* arr, size_t arr_len) {
    (void)args; (void)argc; (void)arr; (void)arr_len;
    auto fn = [&](auto& self, int32_t nid) -> NativeVal {
        if (ctx.status != 0) return {};
        if (!tick_ok(ctx)) return {};
        switch (nid) {
        case 0: {
            if (0u < argc) return args[0u];
            return ctx.slots[0u];
        }
        case 1: {
            if (1u < argc) return args[1u];
            return ctx.slots[1u];
        }
        case 2: {
            NativeVal v{}; v.lanes[0] = static_cast<__int128>(0LL); return v;
        }
        case 3: {
            NativeVal v{}; v.lanes[0] = static_cast<__int128>(1LL); return v;
        }
        case 4: {
            NativeVal a = self(self, 1);
            NativeVal b = self(self, 2);
            if (ctx.status != 0) return {};
            NativeVal r{};
            r.lanes[0] = (a.lanes[0] == b.lanes[0]) ? 1 : 0; return r;
        }
        case 5: {
            NativeVal a = self(self, 0);
            NativeVal b = self(self, 3);
            if (ctx.status != 0) return {};
            NativeVal r{};
            if (__builtin_add_overflow(a.lanes[0], b.lanes[0], &r.lanes[0])) { ctx.status = 1; return {}; } return r;
        }
        case 6: {
            NativeVal a = self(self, 1);
            NativeVal b = self(self, 3);
            if (ctx.status != 0) return {};
            NativeVal r{};
            if (__builtin_sub_overflow(a.lanes[0], b.lanes[0], &r.lanes[0])) { ctx.status = 1; return {}; } return r;
        }
        case 7: {
            NativeVal t{}; t.carrier = 0u; t.modulus = 0ULL; t.arity = 2u; t.is_rat = (t.carrier == 2u); t.is_iv = (t.carrier == 3u);
            { NativeVal ek = self(self, 5); if (ctx.status != 0) return {}; t.lanes[0] = ek.lanes[0]; t.rat_num[0] = ek.is_rat ? ek.rat_num[0] : ek.lanes[0]; t.rat_den[0] = ek.is_rat ? ek.rat_den[0] : 1; t.iv_lo[0] = ek.is_iv ? ek.iv_lo[0] : (ek.lanes[0] << 64); t.iv_hi[0] = ek.is_iv ? ek.iv_hi[0] : (ek.lanes[0] << 64); }
            { NativeVal ek = self(self, 3); if (ctx.status != 0) return {}; t.lanes[1] = ek.lanes[0]; t.rat_num[1] = ek.is_rat ? ek.rat_num[0] : ek.lanes[0]; t.rat_den[1] = ek.is_rat ? ek.rat_den[0] : 1; t.iv_lo[1] = ek.is_iv ? ek.iv_lo[0] : (ek.lanes[0] << 64); t.iv_hi[1] = ek.is_iv ? ek.iv_hi[0] : (ek.lanes[0] << 64); }
            return t;
        }
        case 8: {
            NativeVal t{}; t.carrier = 0u; t.modulus = 0ULL; t.arity = 2u; t.is_rat = (t.carrier == 2u); t.is_iv = (t.carrier == 3u);
            { NativeVal ek = self(self, 5); if (ctx.status != 0) return {}; t.lanes[0] = ek.lanes[0]; t.rat_num[0] = ek.is_rat ? ek.rat_num[0] : ek.lanes[0]; t.rat_den[0] = ek.is_rat ? ek.rat_den[0] : 1; t.iv_lo[0] = ek.is_iv ? ek.iv_lo[0] : (ek.lanes[0] << 64); t.iv_hi[0] = ek.is_iv ? ek.iv_hi[0] : (ek.lanes[0] << 64); }
            { NativeVal ek = self(self, 6); if (ctx.status != 0) return {}; t.lanes[1] = ek.lanes[0]; t.rat_num[1] = ek.is_rat ? ek.rat_num[0] : ek.lanes[0]; t.rat_den[1] = ek.is_rat ? ek.rat_den[0] : 1; t.iv_lo[1] = ek.is_iv ? ek.iv_lo[0] : (ek.lanes[0] << 64); t.iv_hi[1] = ek.is_iv ? ek.iv_hi[0] : (ek.lanes[0] << 64); }
            return t;
        }
        case 9: {
            NativeVal c = self(self, 4); if (ctx.status != 0) return {};
            return (c.lanes[0] != 0) ? self(self, 7) : self(self, 8);
        }
        default: ctx.status = 4; return {};
        }
    };
    return fn(fn, 9);
}

static NativeVal eval_organ_10004(NativeCtx& ctx, const NativeVal* args, size_t argc, const __int128* arr, size_t arr_len) {
    (void)args; (void)argc; (void)arr; (void)arr_len;
    auto fn = [&](auto& self, int32_t nid) -> NativeVal {
        if (ctx.status != 0) return {};
        if (!tick_ok(ctx)) return {};
        switch (nid) {
        case 0: {
            if (0u < argc) return args[0u];
            return ctx.slots[0u];
        }
        case 1: {
            if (1u < argc) return args[1u];
            return ctx.slots[1u];
        }
        case 2: {
            if (ctx.depth >= 32u) { ctx.status = 2; return {}; }
            NativeVal cargs[4]{}; size_t cargc = 0;
            cargs[0] = self(self, 0); if (ctx.status != 0) return {}; cargc = 1;
            cargs[1] = self(self, 1); if (ctx.status != 0) return {}; cargc = 2;
            ++ctx.depth; NativeVal cr = eval_organ_dispatch(ctx, 10007u, cargs, cargc, arr, arr_len); --ctx.depth; return cr;
        }
        case 3: {
            NativeVal t = self(self, 2);
            if (ctx.status != 0) return {};
            if (0u >= t.arity) { ctx.status = 4; return {}; }
            NativeVal r{}; r.carrier = t.carrier; r.modulus = t.modulus; r.is_rat = t.is_rat; r.is_iv = t.is_iv;
            r.lanes[0] = t.lanes[0u]; r.rat_num[0] = t.rat_num[0u]; r.rat_den[0] = t.rat_den[0u];
            r.iv_lo[0] = t.iv_lo[0u]; r.iv_hi[0] = t.iv_hi[0u]; return r;
        }
        case 4: {
            NativeVal t = self(self, 2);
            if (ctx.status != 0) return {};
            if (1u >= t.arity) { ctx.status = 4; return {}; }
            NativeVal r{}; r.carrier = t.carrier; r.modulus = t.modulus; r.is_rat = t.is_rat; r.is_iv = t.is_iv;
            r.lanes[0] = t.lanes[1u]; r.rat_num[0] = t.rat_num[1u]; r.rat_den[0] = t.rat_den[1u];
            r.iv_lo[0] = t.iv_lo[1u]; r.iv_hi[0] = t.iv_hi[1u]; return r;
        }
        case 5: {
            if (ctx.depth >= 32u) { ctx.status = 2; return {}; }
            NativeVal cargs[4]{}; size_t cargc = 0;
            cargs[0] = self(self, 3); if (ctx.status != 0) return {}; cargc = 1;
            cargs[1] = self(self, 4); if (ctx.status != 0) return {}; cargc = 2;
            ++ctx.depth; NativeVal cr = eval_organ_dispatch(ctx, 10008u, cargs, cargc, arr, arr_len); --ctx.depth; return cr;
        }
        case 6: {
            NativeVal t = self(self, 5);
            if (ctx.status != 0) return {};
            if (0u >= t.arity) { ctx.status = 4; return {}; }
            NativeVal r{}; r.carrier = t.carrier; r.modulus = t.modulus; r.is_rat = t.is_rat; r.is_iv = t.is_iv;
            r.lanes[0] = t.lanes[0u]; r.rat_num[0] = t.rat_num[0u]; r.rat_den[0] = t.rat_den[0u];
            r.iv_lo[0] = t.iv_lo[0u]; r.iv_hi[0] = t.iv_hi[0u]; return r;
        }
        case 7: {
            NativeVal t = self(self, 5);
            if (ctx.status != 0) return {};
            if (1u >= t.arity) { ctx.status = 4; return {}; }
            NativeVal r{}; r.carrier = t.carrier; r.modulus = t.modulus; r.is_rat = t.is_rat; r.is_iv = t.is_iv;
            r.lanes[0] = t.lanes[1u]; r.rat_num[0] = t.rat_num[1u]; r.rat_den[0] = t.rat_den[1u];
            r.iv_lo[0] = t.iv_lo[1u]; r.iv_hi[0] = t.iv_hi[1u]; return r;
        }
        case 8: {
            NativeVal v{}; v.lanes[0] = static_cast<__int128>(2LL); return v;
        }
        case 9: {
            NativeVal a = self(self, 8);
            NativeVal b = self(self, 6);
            if (ctx.status != 0) return {};
            NativeVal r{};
            if (__builtin_mul_overflow(a.lanes[0], b.lanes[0], &r.lanes[0])) { ctx.status = 1; return {}; } return r;
        }
        case 10: {
            NativeVal a = self(self, 9);
            NativeVal b = self(self, 7);
            if (ctx.status != 0) return {};
            NativeVal r{};
            if (__builtin_add_overflow(a.lanes[0], b.lanes[0], &r.lanes[0])) { ctx.status = 1; return {}; } return r;
        }
        default: ctx.status = 4; return {};
        }
    };
    return fn(fn, 10);
}

static NativeVal eval_organ_100000(NativeCtx& ctx, const NativeVal* args, size_t argc, const __int128* arr, size_t arr_len) {
    (void)args; (void)argc; (void)arr; (void)arr_len;
    auto fn = [&](auto& self, int32_t nid) -> NativeVal {
        if (ctx.status != 0) return {};
        if (!tick_ok(ctx)) return {};
        switch (nid) {
        case 0: {
            NativeVal v{}; v.lanes[0] = static_cast<__int128>(0LL); return v;
        }
        case 1: {
            NativeVal ix = self(self, 0);
            if (ctx.status != 0) return {};
            NativeVal v{}; v.lanes[0] = (ix.lanes[0] >= 0 && static_cast<size_t>(ix.lanes[0]) < arr_len) ? arr[static_cast<size_t>(ix.lanes[0])] : 0; return v;
        }
        case 2: {
            if (0u < argc) return args[0u];
            return ctx.slots[0u];
        }
        case 3: {
            NativeVal a = self(self, 1);
            NativeVal b = self(self, 2);
            if (ctx.status != 0) return {};
            NativeVal r{};
            if (__builtin_add_overflow(a.lanes[0], b.lanes[0], &r.lanes[0])) { ctx.status = 1; return {}; } return r;
        }
        default: ctx.status = 4; return {};
        }
    };
    return fn(fn, 3);
}

static NativeVal eval_organ_100002(NativeCtx& ctx, const NativeVal* args, size_t argc, const __int128* arr, size_t arr_len) {
    (void)args; (void)argc; (void)arr; (void)arr_len;
    auto fn = [&](auto& self, int32_t nid) -> NativeVal {
        if (ctx.status != 0) return {};
        if (!tick_ok(ctx)) return {};
        switch (nid) {
        case 0: {
            if (3u < argc) return args[3u];
            return ctx.slots[3u];
        }
        case 1: {
            NativeVal v{}; v.lanes[0] = static_cast<__int128>(16LL); return v;
        }
        case 2: {
            NativeVal a = self(self, 0);
            NativeVal b = self(self, 1);
            if (ctx.status != 0) return {};
            NativeVal r{};
            r.lanes[0] = (a.lanes[0] < b.lanes[0]) ? 1 : 0; return r;
        }
        default: ctx.status = 4; return {};
        }
    };
    return fn(fn, 2);
}

static NativeVal eval_organ_100003(NativeCtx& ctx, const NativeVal* args, size_t argc, const __int128* arr, size_t arr_len) {
    (void)args; (void)argc; (void)arr; (void)arr_len;
    auto fn = [&](auto& self, int32_t nid) -> NativeVal {
        if (ctx.status != 0) return {};
        if (!tick_ok(ctx)) return {};
        switch (nid) {
        case 0: {
            NativeVal v{}; v.lanes[0] = static_cast<__int128>(100LL); return v;
        }
        case 1: {
            if (3u < argc) return args[3u];
            return ctx.slots[3u];
        }
        case 2: {
            NativeVal a = self(self, 0);
            NativeVal b = self(self, 1);
            if (ctx.status != 0) return {};
            NativeVal r{};
            if (__builtin_sub_overflow(a.lanes[0], b.lanes[0], &r.lanes[0])) { ctx.status = 1; return {}; } return r;
        }
        default: ctx.status = 4; return {};
        }
    };
    return fn(fn, 2);
}

static NativeVal eval_organ_dispatch(NativeCtx& ctx, uint32_t oid, const NativeVal* args, size_t argc, const __int128* arr, size_t arr_len) {
    (void)ctx; (void)args; (void)argc; (void)arr; (void)arr_len;
    switch (oid) {
        case 10000u: return eval_organ_10000(ctx, args, argc, arr, arr_len);
        case 10001u: return eval_organ_10001(ctx, args, argc, arr, arr_len);
        case 10005u: return eval_organ_10005(ctx, args, argc, arr, arr_len);
        case 10003u: return eval_organ_10003(ctx, args, argc, arr, arr_len);
        case 10006u: return eval_organ_10006(ctx, args, argc, arr, arr_len);
        case 10007u: return eval_organ_10007(ctx, args, argc, arr, arr_len);
        case 10008u: return eval_organ_10008(ctx, args, argc, arr, arr_len);
        case 10004u: return eval_organ_10004(ctx, args, argc, arr, arr_len);
        case 100000u: return eval_organ_100000(ctx, args, argc, arr, arr_len);
        case 100002u: return eval_organ_100002(ctx, args, argc, arr, arr_len);
        case 100003u: return eval_organ_100003(ctx, args, argc, arr, arr_len);
        default: ctx.status = 4; return {};
    }
}

} // namespace

extern "C" {

int64_t fn_native_eval(uint32_t organ_id, int64_t x0, int64_t x1, int32_t* st_out) {
    NativeCtx ctx{};
    NativeVal args[2]{};
    args[0].lanes[0] = static_cast<__int128>(x0); args[0].iv_lo[0] = static_cast<__int128>(x0) << 64; args[0].iv_hi[0] = args[0].iv_lo[0]; args[0].rat_num[0] = x0; args[0].rat_den[0] = 1; args[0].is_rat = true;
    args[1].lanes[0] = static_cast<__int128>(x1); args[1].iv_lo[0] = static_cast<__int128>(x1) << 64; args[1].iv_hi[0] = args[1].iv_lo[0]; args[1].rat_num[0] = x1; args[1].rat_den[0] = 1; args[1].is_rat = true;
    NativeVal r = eval_organ_dispatch(ctx, organ_id, args, 2u, nullptr, 0u);
    if (st_out) *st_out = ctx.status;
    return r.is_iv ? static_cast<int64_t>(r.iv_lo[0]) : static_cast<int64_t>(r.lanes[0]);
}

void fn_native_eval_rat(uint32_t organ_id, int64_t n0, int64_t d0, int64_t n1, int64_t d1,
                        int64_t* num_out, int64_t* den_out, int32_t* st_out) {
    NativeCtx ctx{};
    NativeVal args[2]{};
    args[0] = make_rat_norm(n0, d0, ctx);
    args[1] = make_rat_norm(n1, d1, ctx);
    NativeVal r{};
    if (ctx.status == 0) r = eval_organ_dispatch(ctx, organ_id, args, 2u, nullptr, 0u);
    if (st_out) *st_out = ctx.status;
    if (num_out) *num_out = static_cast<int64_t>(r.is_rat ? r.rat_num[0] : r.lanes[0]);
    if (den_out) *den_out = static_cast<int64_t>(r.is_rat ? r.rat_den[0] : 1);
}

int32_t fn_native_eval_full(uint32_t organ_id, const FnNativeFullVal* args, uint32_t argc,
                            const int64_t* arr, uint32_t arr_len, FnNativeFullVal* out) {
    NativeCtx ctx{};
    NativeVal nargs[8]{};
    uint32_t uc = std::min<uint32_t>(argc, 8u);
    for (uint32_t i = 0u; i < uc; ++i) {
        nargs[i].carrier = args[i].carrier; nargs[i].arity = args[i].arity;
        nargs[i].is_rat = (args[i].is_rat != 0u); nargs[i].is_iv = (args[i].is_iv != 0u);
        nargs[i].modulus = args[i].modulus;
        for (int k = 0; k < 4; ++k) {
            nargs[i].lanes[k] = unpack_i128(args[i].lanes[k]);
            nargs[i].rat_num[k] = unpack_i128(args[i].rat_num[k]);
            nargs[i].rat_den[k] = unpack_i128(args[i].rat_den[k]);
            nargs[i].iv_lo[k] = unpack_i128(args[i].iv_lo[k]);
            nargs[i].iv_hi[k] = unpack_i128(args[i].iv_hi[k]);
        }
    }
    std::vector<__int128> narr(arr_len);
    for (uint32_t i = 0u; i < arr_len; ++i) narr[i] = static_cast<__int128>(arr[i]);
    NativeVal r = eval_organ_dispatch(ctx, organ_id, nargs, uc, narr.empty() ? nullptr : narr.data(), narr.size());
    if (out) {
        out->carrier = r.carrier; out->arity = r.arity; out->is_rat = r.is_rat ? 1u : 0u;
        out->is_iv = r.is_iv ? 1u : 0u; out->modulus = r.modulus;
        for (int k = 0; k < 4; ++k) {
            out->lanes[k] = pack_i128(r.lanes[k]);
            out->rat_num[k] = pack_i128(r.rat_num[k]);
            out->rat_den[k] = pack_i128(r.rat_den[k]);
            out->iv_lo[k] = pack_i128(r.iv_lo[k]);
            out->iv_hi[k] = pack_i128(r.iv_hi[k]);
        }
    }
    g_last_native_ticks = ctx.ticks;
    return ctx.status;
}

uint64_t fn_native_last_ticks() { return g_last_native_ticks; }

int32_t fn_eval_routed_task_full(uint32_t task_id, const FnNativeFullVal* args, uint32_t argc,
                                 const int64_t* arr, uint32_t arr_len, FnNativeFullVal* out) {
    NativeCtx ctx{};
    uint32_t oid = 0u;
    int64_t lo = 0;
    int64_t hi = -1;
    uint64_t max_tk = 0u;
    switch (task_id) {
        case 0u: oid = 10003u; lo = -1000000000LL; hi = 1000000000LL; max_tk = 32ULL; break;
        default: return 4;
    }
    ctx.fuel = max_tk;
    NativeVal nargs[8]{};
    uint32_t uc = std::min<uint32_t>(argc, 8u);
    for (uint32_t i = 0u; i < uc; ++i) {
        __int128 lane0 = unpack_i128(args[i].lanes[0]);
        if (lane0 < static_cast<__int128>(lo) || lane0 > static_cast<__int128>(hi)) {
            return 5;
        }
        nargs[i].carrier = args[i].carrier; nargs[i].arity = args[i].arity;
        nargs[i].is_rat = (args[i].is_rat != 0u); nargs[i].is_iv = (args[i].is_iv != 0u);
        nargs[i].modulus = args[i].modulus;
        for (int k = 0; k < 4; ++k) {
            nargs[i].lanes[k] = unpack_i128(args[i].lanes[k]);
            nargs[i].rat_num[k] = unpack_i128(args[i].rat_num[k]);
            nargs[i].rat_den[k] = unpack_i128(args[i].rat_den[k]);
            nargs[i].iv_lo[k] = unpack_i128(args[i].iv_lo[k]);
            nargs[i].iv_hi[k] = unpack_i128(args[i].iv_hi[k]);
        }
    }
    std::vector<__int128> narr(arr_len);
    for (uint32_t i = 0u; i < arr_len; ++i) narr[i] = static_cast<__int128>(arr[i]);
    NativeVal r = eval_organ_dispatch(ctx, oid, nargs, uc, narr.empty() ? nullptr : narr.data(), narr.size());
    if (out) {
        out->carrier = r.carrier; out->arity = r.arity; out->is_rat = r.is_rat ? 1u : 0u;
        out->is_iv = r.is_iv ? 1u : 0u; out->modulus = r.modulus;
        for (int k = 0; k < 4; ++k) {
            out->lanes[k] = pack_i128(r.lanes[k]);
            out->rat_num[k] = pack_i128(r.rat_num[k]);
            out->rat_den[k] = pack_i128(r.rat_den[k]);
            out->iv_lo[k] = pack_i128(r.iv_lo[k]);
            out->iv_hi[k] = pack_i128(r.iv_hi[k]);
        }
    }
    g_last_native_ticks = ctx.ticks;
    return ctx.status;
}

} // extern "C"

#include <cstddef>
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
static RTVal organ_0(RTVal, const int64_t*, int32_t, ExecCtx&);
static RTVal organ_1(RTVal, const int64_t*, int32_t, ExecCtx&);
static RTVal organ_10000(RTVal, const int64_t*, int32_t, ExecCtx&);
static RTVal organ_10001(RTVal, const int64_t*, int32_t, ExecCtx&);
static RTVal organ_10002(RTVal, RTVal, RTVal, RTVal, const int64_t*, int32_t, ExecCtx&);
static RTVal organ_10003(RTVal, RTVal, RTVal, RTVal, const int64_t*, int32_t, ExecCtx&);
static RTVal organ_0(RTVal p0, const int64_t* arr, int32_t n, ExecCtx& ctx) {
  std::array<RTVal, 16> s{};
  s[0] = p0;
  s[15] = RTVal::scalar(static_cast<__int128>(n));
  if (++ctx.ticks > ctx.tick_budget) { ctx.status = 2; return RTVal::scalar(0); }
  if (++ctx.ticks > ctx.tick_budget) { ctx.status = 2; return RTVal::scalar(0); }
  RTVal t0 = RTVal::scalar(static_cast<__int128>(1LL));
  if (++ctx.ticks > ctx.tick_budget) { ctx.status = 2; return RTVal::scalar(0); }
  RTVal t1 = s[0];
  if (++ctx.ticks > ctx.tick_budget) { ctx.status = 2; return RTVal::scalar(0); }
  RTVal t2 = RTVal::scalar(static_cast<__int128>(0LL));
  RTVal t3 = t2;
  RTVal t3_si = s[2], t3_ss = s[3];
  for (__int128 t3_i = t0.lanes[0]; t3_i <= t1.lanes[0]; ++t3_i) {
    if (++ctx.ticks > ctx.tick_budget) { ctx.status = 2; s[2] = t3_si; s[3] = t3_ss; return RTVal::scalar(0); }
    s[2] = RTVal::scalar(t3_i);
    s[3] = t3;
    if (++ctx.ticks > ctx.tick_budget) { ctx.status = 2; return RTVal::scalar(0); }
    if (++ctx.ticks > ctx.tick_budget) { ctx.status = 2; return RTVal::scalar(0); }
    RTVal t4 = s[3];
    if (++ctx.ticks > ctx.tick_budget) { ctx.status = 2; return RTVal::scalar(0); }
    RTVal t5 = s[2];
    __int128 t6_x = 0;
    if (!rt_add(t4.lanes[0], t5.lanes[0], t6_x)) { ctx.status = 1; return RTVal::scalar(0); }
    RTVal t6 = RTVal::scalar(t6_x);
    t3 = t6;
  }
  s[2] = t3_si; s[3] = t3_ss;
  return t3;
}

static RTVal organ_1(RTVal p0, const int64_t* arr, int32_t n, ExecCtx& ctx) {
  std::array<RTVal, 16> s{};
  s[0] = p0;
  s[15] = RTVal::scalar(static_cast<__int128>(n));
  if (++ctx.ticks > ctx.tick_budget) { ctx.status = 2; return RTVal::scalar(0); }
  if (++ctx.ticks > ctx.tick_budget) { ctx.status = 2; return RTVal::scalar(0); }
  if (++ctx.ticks > ctx.tick_budget) { ctx.status = 2; return RTVal::scalar(0); }
  RTVal t0 = s[0];
  if (++ctx.ticks > ctx.tick_budget) { ctx.status = 2; return RTVal::scalar(0); }
  if (++ctx.ticks > ctx.tick_budget) { ctx.status = 2; return RTVal::scalar(0); }
  RTVal t1 = s[0];
  if (++ctx.ticks > ctx.tick_budget) { ctx.status = 2; return RTVal::scalar(0); }
  RTVal t2 = RTVal::scalar(static_cast<__int128>(1LL));
  __int128 t3_x = 0;
  if (!rt_add(t1.lanes[0], t2.lanes[0], t3_x)) { ctx.status = 1; return RTVal::scalar(0); }
  RTVal t3 = RTVal::scalar(t3_x);
  __int128 t4_x = 0;
  if (!rt_mul(t0.lanes[0], t3.lanes[0], t4_x)) { ctx.status = 1; return RTVal::scalar(0); }
  RTVal t4 = RTVal::scalar(t4_x);
  if (++ctx.ticks > ctx.tick_budget) { ctx.status = 2; return RTVal::scalar(0); }
  RTVal t5 = RTVal::scalar(static_cast<__int128>(2LL));
  __int128 t6_x = 0;
  t6_x = rt_ediv(t4.lanes[0], t5.lanes[0], ctx); if (ctx.status != 0) return RTVal::scalar(0);
  RTVal t6 = RTVal::scalar(t6_x);
  return t6;
}

static RTVal organ_10000(RTVal p0, const int64_t* arr, int32_t n, ExecCtx& ctx) {
  std::array<RTVal, 16> s{};
  s[0] = p0;
  s[15] = RTVal::scalar(static_cast<__int128>(n));
  if (++ctx.ticks > ctx.tick_budget) { ctx.status = 2; return RTVal::scalar(0); }
  if (++ctx.ticks > ctx.tick_budget) { ctx.status = 2; return RTVal::scalar(0); }
  if (++ctx.ticks > ctx.tick_budget) { ctx.status = 2; return RTVal::scalar(0); }
  if (++ctx.ticks > ctx.tick_budget) { ctx.status = 2; return RTVal::scalar(0); }
  RTVal t0 = RTVal::scalar(static_cast<__int128>(2LL));
  __int128 t1_idx = t0.lanes[0];
  RTVal t1 = RTVal::scalar((arr && t1_idx >= 0 && t1_idx < n) ? static_cast<__int128>(arr[static_cast<size_t>(t1_idx)]) : 0);
  if (++ctx.ticks > ctx.tick_budget) { ctx.status = 2; return RTVal::scalar(0); }
  if (++ctx.ticks > ctx.tick_budget) { ctx.status = 2; return RTVal::scalar(0); }
  RTVal t2 = RTVal::scalar(static_cast<__int128>(2LL));
  if (++ctx.ticks > ctx.tick_budget) { ctx.status = 2; return RTVal::scalar(0); }
  if (++ctx.ticks > ctx.tick_budget) { ctx.status = 2; return RTVal::scalar(0); }
  RTVal t3 = RTVal::scalar(static_cast<__int128>(1LL));
  __int128 t4_idx = t3.lanes[0];
  RTVal t4 = RTVal::scalar((arr && t4_idx >= 0 && t4_idx < n) ? static_cast<__int128>(arr[static_cast<size_t>(t4_idx)]) : 0);
  __int128 t5_x = 0;
  if (!rt_mul(t2.lanes[0], t4.lanes[0], t5_x)) { ctx.status = 1; return RTVal::scalar(0); }
  RTVal t5 = RTVal::scalar(t5_x);
  __int128 t6_x = 0;
  if (!rt_sub(t1.lanes[0], t5.lanes[0], t6_x)) { ctx.status = 1; return RTVal::scalar(0); }
  RTVal t6 = RTVal::scalar(t6_x);
  if (++ctx.ticks > ctx.tick_budget) { ctx.status = 2; return RTVal::scalar(0); }
  if (++ctx.ticks > ctx.tick_budget) { ctx.status = 2; return RTVal::scalar(0); }
  RTVal t7 = RTVal::scalar(static_cast<__int128>(0LL));
  __int128 t8_idx = t7.lanes[0];
  RTVal t8 = RTVal::scalar((arr && t8_idx >= 0 && t8_idx < n) ? static_cast<__int128>(arr[static_cast<size_t>(t8_idx)]) : 0);
  __int128 t9_x = 0;
  if (!rt_add(t6.lanes[0], t8.lanes[0], t9_x)) { ctx.status = 1; return RTVal::scalar(0); }
  RTVal t9 = RTVal::scalar(t9_x);
  return t9;
}

static RTVal organ_10001(RTVal p0, const int64_t* arr, int32_t n, ExecCtx& ctx) {
  std::array<RTVal, 16> s{};
  s[0] = p0;
  s[15] = RTVal::scalar(static_cast<__int128>(n));
  if (++ctx.ticks > ctx.tick_budget) { ctx.status = 2; return RTVal::scalar(0); }
  if (++ctx.ticks > ctx.tick_budget) { ctx.status = 2; return RTVal::scalar(0); }
  ctx.status = 4; return RTVal::scalar(0);
  if (++ctx.ticks > ctx.tick_budget) { ctx.status = 2; return RTVal::scalar(0); }
  RTVal t0 = RTVal::scalar(static_cast<__int128>(1LL));
  __int128 t1_x = 0;
  t1_x = rt_shr(RTVal::scalar(0).lanes[0], t0.lanes[0]);
  RTVal t1 = RTVal::scalar(t1_x);
  return t1;
}

static RTVal organ_10002(RTVal p0, RTVal p1, RTVal p2, RTVal p3, const int64_t* arr, int32_t n, ExecCtx& ctx) {
  std::array<RTVal, 16> s{};
  s[0] = p0;
  s[1] = p1;
  s[2] = p2;
  s[3] = p3;
  s[15] = RTVal::scalar(static_cast<__int128>(n));
  if (++ctx.ticks > ctx.tick_budget) { ctx.status = 2; return RTVal::scalar(0); }
  if (++ctx.ticks > ctx.tick_budget) { ctx.status = 2; return RTVal::scalar(0); }
  if (++ctx.ticks > ctx.tick_budget) { ctx.status = 2; return RTVal::scalar(0); }
  RTVal t0 = s[0];
  if (++ctx.ticks > ctx.tick_budget) { ctx.status = 2; return RTVal::scalar(0); }
  RTVal t1 = RTVal::scalar(static_cast<__int128>(0LL));
  __int128 t2_x = 0;
  t2_x = (t0.lanes[0] != t1.lanes[0]) ? 1 : 0;
  RTVal t2 = RTVal::scalar(t2_x);
  RTVal t3;
  if (t2.lanes[0] != 0) {
    if (++ctx.ticks > ctx.tick_budget) { ctx.status = 2; return RTVal::scalar(0); }
    if (++ctx.ticks > ctx.tick_budget) { ctx.status = 2; return RTVal::scalar(0); }
    RTVal t4 = s[2];
    if (++ctx.ticks > ctx.tick_budget) { ctx.status = 2; return RTVal::scalar(0); }
    RTVal t5 = RTVal::scalar(static_cast<__int128>(1LL));
    __int128 t6_x = 0;
    t6_x = (t4.lanes[0] != t5.lanes[0]) ? 1 : 0;
    RTVal t6 = RTVal::scalar(t6_x);
    t3 = t6;
  } else {
    if (++ctx.ticks > ctx.tick_budget) { ctx.status = 2; return RTVal::scalar(0); }
    RTVal t7 = RTVal::scalar(static_cast<__int128>(1LL));
    t3 = t7;
  }
  return t3;
}

static RTVal organ_10003(RTVal p0, RTVal p1, RTVal p2, RTVal p3, const int64_t* arr, int32_t n, ExecCtx& ctx) {
  std::array<RTVal, 16> s{};
  s[0] = p0;
  s[1] = p1;
  s[2] = p2;
  s[3] = p3;
  s[15] = RTVal::scalar(static_cast<__int128>(n));
  if (++ctx.ticks > ctx.tick_budget) { ctx.status = 2; return RTVal::scalar(0); }
  if (++ctx.ticks > ctx.tick_budget) { ctx.status = 2; return RTVal::scalar(0); }
  if (++ctx.ticks > ctx.tick_budget) { ctx.status = 2; return RTVal::scalar(0); }
  RTVal t0 = s[0];
  if (++ctx.ticks > ctx.tick_budget) { ctx.status = 2; return RTVal::scalar(0); }
  RTVal t1 = RTVal::scalar(static_cast<__int128>(16LL));
  __int128 t2_x = 0;
  if (!rt_mul(t0.lanes[0], t1.lanes[0], t2_x)) { ctx.status = 1; return RTVal::scalar(0); }
  RTVal t2 = RTVal::scalar(t2_x);
  if (++ctx.ticks > ctx.tick_budget) { ctx.status = 2; return RTVal::scalar(0); }
  if (++ctx.ticks > ctx.tick_budget) { ctx.status = 2; return RTVal::scalar(0); }
  RTVal t3 = s[3];
  if (++ctx.ticks > ctx.tick_budget) { ctx.status = 2; return RTVal::scalar(0); }
  RTVal t4 = RTVal::scalar(static_cast<__int128>(2LL));
  __int128 t5_x = 0;
  if (!rt_mul(t3.lanes[0], t4.lanes[0], t5_x)) { ctx.status = 1; return RTVal::scalar(0); }
  RTVal t5 = RTVal::scalar(t5_x);
  __int128 t6_x = 0;
  if (!rt_sub(t2.lanes[0], t5.lanes[0], t6_x)) { ctx.status = 1; return RTVal::scalar(0); }
  RTVal t6 = RTVal::scalar(t6_x);
  return t6;
}

static RTVal dispatch_organ_by_id(int32_t oid, const RTVal* args, uint8_t argc, const int64_t* arr, int32_t n, ExecCtx& ctx) {
  if (oid < 0) { ctx.status = 4; return RTVal::scalar(0); }
  RTVal ps[8]{};
  uint8_t na = (argc < 8) ? argc : 8;
  if (args) { for (uint8_t i = 0; i < na; ++i) ps[i] = args[i]; }
  switch (static_cast<uint32_t>(oid)) {
    case 0: return organ_0(ps[0], arr, n, ctx);
    case 1: return organ_1(ps[0], arr, n, ctx);
    default: ctx.status = 4; return RTVal::scalar(0);
  }
}
extern "C" int32_t fn_eval_organ_i128(
    uint32_t organ_id, const int64_t* params, uint8_t num_params,
    const int64_t* arr, int32_t n, uint64_t tick_budget,
    __int128* lanes128_out, uint8_t* arity_out, uint64_t* ticks_out, int32_t* status_out) {
  ExecCtx ctx{0, tick_budget, 0, 0};
  RTVal res = RTVal::scalar(0);
  uint8_t expect_ret = 1;
  std::array<RTVal, 8> ps{};
  uint8_t np = (num_params < 8) ? num_params : 8;
  if (params) { for (uint8_t i = 0; i < np; ++i) ps[i] = RTVal::scalar(params[i]); }
  switch (organ_id) {
    case 0: expect_ret = 1; res = organ_0(ps[0], arr, n, ctx); break;
    case 1: expect_ret = 1; res = organ_1(ps[0], arr, n, ctx); break;
    case 10000: expect_ret = 1; res = organ_10000(ps[0], arr, n, ctx); break;
    case 10001: expect_ret = 1; res = organ_10001(ps[0], arr, n, ctx); break;
    case 10002: expect_ret = 1; res = organ_10002(ps[0], ps[1], ps[2], ps[3], arr, n, ctx); break;
    case 10003: expect_ret = 1; res = organ_10003(ps[0], ps[1], ps[2], ps[3], arr, n, ctx); break;
    default: ctx.status = 4; break;
  }
  if (ticks_out) *ticks_out = ctx.ticks;
  if (ctx.status != 0) {
    if (status_out) *status_out = ctx.status;
    if (arity_out) *arity_out = 0;
    return ctx.status;
  }
  if (expect_ret == 1 && (res.lanes[0] < kSafeI64Min || res.lanes[0] > kSafeI64Max)) {
    if (status_out) *status_out = 1;
    if (arity_out) *arity_out = 0;
    return 1;
  }
  if (arity_out) *arity_out = res.arity;
  if (lanes128_out) {
    for (uint8_t k = 0; k < res.arity && k < 4; ++k) lanes128_out[k] = res.lanes[k];
  }
  if (status_out) *status_out = 0;
  return 0;
}
extern "C" int32_t fn_eval_organ_full(
    uint32_t organ_id, const int64_t* params, uint8_t num_params,
    const int64_t* arr, int32_t n, uint64_t tick_budget,
    int64_t* lanes_out, uint8_t* arity_out, uint64_t* ticks_out, int32_t* status_out) {
  __int128 lanes128[4]{0, 0, 0, 0};
  uint8_t ar = 0; int32_t st = 0;
  fn_eval_organ_i128(organ_id, params, num_params, arr, n, tick_budget, lanes128, &ar, ticks_out, &st);
  if (st != 0) { if (status_out) *status_out = st; if (arity_out) *arity_out = 0; return st; }
  for (uint8_t k = 0; k < ar && k < 4; ++k) {
    if (lanes128[k] < kSafeI64Min || lanes128[k] > kSafeI64Max) {
      if (status_out) *status_out = 1; if (arity_out) *arity_out = 0; return 1;
    }
  }
  if (arity_out) *arity_out = ar;
  if (lanes_out) { for (uint8_t k = 0; k < ar && k < 4; ++k) lanes_out[k] = static_cast<int64_t>(lanes128[k]); }
  if (status_out) *status_out = 0;
  return 0;
}
extern "C" int64_t fn_eval_organ(uint32_t organ_id, const int64_t* params, const int64_t* arr, int32_t n, int32_t* status_out) {
  int64_t lanes[4]{0, 0, 0, 0};
  fn_eval_organ_full(organ_id, params, 4, arr, n, 50000000ULL, lanes, nullptr, nullptr, status_out);
  return lanes[0];
}
extern "C" int32_t fn_eval_task_i128(
    uint32_t task_idx, const int64_t* params, uint8_t num_params,
    const int64_t* arr, int32_t n, uint64_t tick_budget,
    __int128* lanes128_out, uint8_t* arity_out, uint64_t* ticks_out, int32_t* status_out) {
  switch (task_idx) {
    case 0: {
      if (num_params < 1 || !params || params[0] < 0LL || params[0] > 1000000000LL) {
        if (status_out) *status_out = 4; if (arity_out) *arity_out = 0; if (ticks_out) *ticks_out = 0; return 4;
      }
      uint64_t eff_budget = (tick_budget < 20ULL) ? tick_budget : 20ULL;
      return fn_eval_organ_i128(1u, params, num_params, arr, n, eff_budget, lanes128_out, arity_out, ticks_out, status_out);
    }
    default: if (status_out) *status_out = 4; if (arity_out) *arity_out = 0; if (ticks_out) *ticks_out = 0; return 4;
  }
}
extern "C" int32_t fn_eval_task_full(
    uint32_t task_idx, const int64_t* params, uint8_t num_params,
    const int64_t* arr, int32_t n, uint64_t tick_budget,
    int64_t* lanes_out, uint8_t* arity_out, uint64_t* ticks_out, int32_t* status_out) {
  __int128 lanes128[4]{0, 0, 0, 0};
  uint8_t ar = 0; int32_t st = 0;
  fn_eval_task_i128(task_idx, params, num_params, arr, n, tick_budget, lanes128, &ar, ticks_out, &st);
  if (st != 0) { if (status_out) *status_out = st; if (arity_out) *arity_out = 0; return st; }
  for (uint8_t k = 0; k < ar && k < 4; ++k) {
    if (lanes128[k] < kSafeI64Min || lanes128[k] > kSafeI64Max) {
      if (status_out) *status_out = 1; if (arity_out) *arity_out = 0; return 1;
    }
  }
  if (arity_out) *arity_out = ar;
  if (lanes_out) { for (uint8_t k = 0; k < ar && k < 4; ++k) lanes_out[k] = static_cast<int64_t>(lanes128[k]); }
  if (status_out) *status_out = 0;
  return 0;
}
extern "C" int64_t fn_eval_task(uint32_t task_idx, const int64_t* params, const int64_t* arr, int32_t n, int32_t* status_out) {
  int64_t lanes[4]{0, 0, 0, 0};
  fn_eval_task_full(task_idx, params, 4, arr, n, 50000000ULL, lanes, nullptr, nullptr, status_out);
  return lanes[0];
}

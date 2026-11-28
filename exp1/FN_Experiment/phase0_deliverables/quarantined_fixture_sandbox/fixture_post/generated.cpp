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
inline __int128 rt_ediv(__int128 a, __int128 b, bool& ok) {
    if (b == 0) return 0;
    if (a == kI128Min && b == -1) { ok = false; return 0; }
    __int128 q = a / b, r = a % b;
    if (r < 0) q += (b > 0) ? -1 : 1;
    return q;
}
inline __int128 rt_emod(__int128 a, __int128 b, bool& ok) {
    if (b == 0) return 0;
    if (a == kI128Min && b == -1) { ok = false; return 0; }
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
static RTVal organ_0(RTVal p0, const int64_t* arr, int32_t n, bool& ok) {
  std::array<RTVal, 16> s{};
  s[0] = p0;
  s[15] = RTVal::scalar(static_cast<__int128>(n));
  RTVal t0 = RTVal::scalar(static_cast<__int128>(1LL));
  RTVal t1 = s[0];
  RTVal t2 = RTVal::scalar(static_cast<__int128>(0LL));
  RTVal t3 = t2;
  RTVal t3_si = s[2], t3_ss = s[3];
  uint64_t t3_guard = 0;
  for (__int128 t3_i = t0.lanes[0]; t3_i <= t1.lanes[0]; ++t3_i) {
    if (++t3_guard > 50000000ULL) { ok = false; s[2] = t3_si; s[3] = t3_ss; return RTVal::scalar(0); }
    s[2] = RTVal::scalar(t3_i);
    s[3] = t3;
    RTVal t4 = s[3];
    RTVal t5 = s[2];
    __int128 t6_x = 0;
    if (!rt_add(t4.lanes[0], t5.lanes[0], t6_x)) { ok = false; return RTVal::scalar(0); }
    RTVal t6 = RTVal::scalar(t6_x);
    t3 = t6;
  }
  s[2] = t3_si; s[3] = t3_ss;
  return t3;
}

static RTVal organ_1(RTVal p0, const int64_t* arr, int32_t n, bool& ok) {
  std::array<RTVal, 16> s{};
  s[0] = p0;
  s[15] = RTVal::scalar(static_cast<__int128>(n));
  RTVal t0 = s[0];
  RTVal t1 = s[0];
  RTVal t2 = RTVal::scalar(static_cast<__int128>(1LL));
  __int128 t3_x = 0;
  if (!rt_add(t1.lanes[0], t2.lanes[0], t3_x)) { ok = false; return RTVal::scalar(0); }
  RTVal t3 = RTVal::scalar(t3_x);
  __int128 t4_x = 0;
  if (!rt_mul(t0.lanes[0], t3.lanes[0], t4_x)) { ok = false; return RTVal::scalar(0); }
  RTVal t4 = RTVal::scalar(t4_x);
  RTVal t5 = RTVal::scalar(static_cast<__int128>(2LL));
  __int128 t6_x = 0;
  t6_x = rt_ediv(t4.lanes[0], t5.lanes[0], ok); if (!ok) return RTVal::scalar(0);
  RTVal t6 = RTVal::scalar(t6_x);
  return t6;
}

static RTVal organ_10000(RTVal p0, const int64_t* arr, int32_t n, bool& ok) {
  std::array<RTVal, 16> s{};
  s[0] = p0;
  s[15] = RTVal::scalar(static_cast<__int128>(n));
  RTVal t0 = RTVal::scalar(static_cast<__int128>(2LL));
  __int128 t1_idx = t0.lanes[0];
  RTVal t1 = RTVal::scalar((arr && t1_idx >= 0 && t1_idx < n) ? static_cast<__int128>(arr[static_cast<size_t>(t1_idx)]) : 0);
  RTVal t2 = RTVal::scalar(static_cast<__int128>(2LL));
  RTVal t3 = RTVal::scalar(static_cast<__int128>(1LL));
  __int128 t4_idx = t3.lanes[0];
  RTVal t4 = RTVal::scalar((arr && t4_idx >= 0 && t4_idx < n) ? static_cast<__int128>(arr[static_cast<size_t>(t4_idx)]) : 0);
  __int128 t5_x = 0;
  if (!rt_mul(t2.lanes[0], t4.lanes[0], t5_x)) { ok = false; return RTVal::scalar(0); }
  RTVal t5 = RTVal::scalar(t5_x);
  __int128 t6_x = 0;
  if (!rt_sub(t1.lanes[0], t5.lanes[0], t6_x)) { ok = false; return RTVal::scalar(0); }
  RTVal t6 = RTVal::scalar(t6_x);
  RTVal t7 = RTVal::scalar(static_cast<__int128>(0LL));
  __int128 t8_idx = t7.lanes[0];
  RTVal t8 = RTVal::scalar((arr && t8_idx >= 0 && t8_idx < n) ? static_cast<__int128>(arr[static_cast<size_t>(t8_idx)]) : 0);
  __int128 t9_x = 0;
  if (!rt_add(t6.lanes[0], t8.lanes[0], t9_x)) { ok = false; return RTVal::scalar(0); }
  RTVal t9 = RTVal::scalar(t9_x);
  return t9;
}

static RTVal organ_10001(RTVal p0, RTVal p1, RTVal p2, RTVal p3, const int64_t* arr, int32_t n, bool& ok) {
  std::array<RTVal, 16> s{};
  s[0] = p0;
  s[1] = p1;
  s[2] = p2;
  s[3] = p3;
  s[15] = RTVal::scalar(static_cast<__int128>(n));
  RTVal t0 = s[0];
  RTVal t1 = RTVal::scalar(static_cast<__int128>(16LL));
  __int128 t2_x = 0;
  if (!rt_mul(t0.lanes[0], t1.lanes[0], t2_x)) { ok = false; return RTVal::scalar(0); }
  RTVal t2 = RTVal::scalar(t2_x);
  RTVal t3 = s[3];
  RTVal t4 = RTVal::scalar(static_cast<__int128>(4LL));
  __int128 t5_x = 0;
  if (!rt_mul(t3.lanes[0], t4.lanes[0], t5_x)) { ok = false; return RTVal::scalar(0); }
  RTVal t5 = RTVal::scalar(t5_x);
  __int128 t6_x = 0;
  if (!rt_sub(t2.lanes[0], t5.lanes[0], t6_x)) { ok = false; return RTVal::scalar(0); }
  RTVal t6 = RTVal::scalar(t6_x);
  return t6;
}

extern "C" int64_t fn_eval_organ(uint32_t organ_id, const int64_t* params, const int64_t* arr, int32_t n, int32_t* status_out) {
  bool ok = true;
  RTVal res = RTVal::scalar(0);
  std::array<RTVal, 4> ps{};
  if (params) { for (int i = 0; i < 4; ++i) ps[i] = RTVal::scalar(params[i]); }
  switch (organ_id) {
    case 0: res = organ_0(ps[0], arr, n, ok); break;
    case 1: res = organ_1(ps[0], arr, n, ok); break;
    case 10000: res = organ_10000(ps[0], arr, n, ok); break;
    case 10001: res = organ_10001(ps[0], ps[1], ps[2], ps[3], arr, n, ok); break;
    default: if (status_out) *status_out = 4; return 0;
  }
  if (!ok) { if (status_out) *status_out = 1; return 0; }
  if (res.lanes[0] < kSafeI64Min || res.lanes[0] > kSafeI64Max) { if (status_out) *status_out = 1; return 0; }
  if (status_out) *status_out = 0;
  return static_cast<int64_t>(res.lanes[0]);
}
extern "C" int64_t fn_eval_task(uint32_t task_idx, const int64_t* params, const int64_t* arr, int32_t n, int32_t* status_out) {
  switch (task_idx) {
    case 0: return fn_eval_organ(1u, params, arr, n, status_out);
    default: if (status_out) *status_out = 4; return 0;
  }
}

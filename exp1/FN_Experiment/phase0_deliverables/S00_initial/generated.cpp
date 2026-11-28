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
extern "C" int64_t fn_eval_organ(uint32_t organ_id, const int64_t* params, const int64_t* arr, int32_t n, int32_t* status_out) {
  bool ok = true;
  RTVal res = RTVal::scalar(0);
  std::array<RTVal, 4> ps{};
  if (params) { for (int i = 0; i < 4; ++i) ps[i] = RTVal::scalar(params[i]); }
  switch (organ_id) {
    default: if (status_out) *status_out = 4; return 0;
  }
  if (!ok) { if (status_out) *status_out = 1; return 0; }
  if (res.lanes[0] < kSafeI64Min || res.lanes[0] > kSafeI64Max) { if (status_out) *status_out = 1; return 0; }
  if (status_out) *status_out = 0;
  return static_cast<int64_t>(res.lanes[0]);
}
extern "C" int64_t fn_eval_task(uint32_t task_idx, const int64_t* params, const int64_t* arr, int32_t n, int32_t* status_out) {
  switch (task_idx) {
    default: if (status_out) *status_out = 4; return 0;
  }
}

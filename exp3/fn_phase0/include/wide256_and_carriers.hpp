#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <numeric>
#include <string>
#include <vector>

namespace fn_exp {

enum class DslTier : uint8_t { Core11 = 0, Memory14 = 1 };

enum class CarrierTag : uint8_t {
    Int128         = 0,
    ModM           = 1,
    ExactRat       = 2,
    IntervalQ64_64 = 3,
};

enum class IntervalStatus : uint8_t {
    Valid              = 0,
    PrecisionExhausted = 1,
    TrapDivZero        = 2,
    TrapDomain         = 3,
};

enum class IntervalCmpOutcome : uint8_t {
    DefinitelyFalse     = 0,
    DefinitelyTrue      = 1,
    IndeterminateOverlap = 2,
};

enum class ObsConsistency : uint8_t {
    Unchecked           = 0,
    SingleValued        = 1,
    InsufficientObs     = 2,
    MultiBranchConflict = 3,
};

struct WideInt256 {
    std::array<uint64_t, 4> limbs{}; // little-endian unsigned magnitude
    bool negative{false};

    static WideInt256 mul_i128_exact(__int128 a, __int128 b) noexcept {
        WideInt256 out;
        if (a == 0 || b == 0) return out;
        out.negative = ((a < 0) != (b < 0));
        unsigned __int128 ua = (a < 0) ? (static_cast<unsigned __int128>(-(a + 1)) + 1u) : static_cast<unsigned __int128>(a);
        unsigned __int128 ub = (b < 0) ? (static_cast<unsigned __int128>(-(b + 1)) + 1u) : static_cast<unsigned __int128>(b);

        uint64_t a0 = static_cast<uint64_t>(ua);
        uint64_t a1 = static_cast<uint64_t>(ua >> 64);
        uint64_t b0 = static_cast<uint64_t>(ub);
        uint64_t b1 = static_cast<uint64_t>(ub >> 64);

        unsigned __int128 p00 = static_cast<unsigned __int128>(a0) * b0;
        unsigned __int128 p01 = static_cast<unsigned __int128>(a0) * b1;
        unsigned __int128 p10 = static_cast<unsigned __int128>(a1) * b0;
        unsigned __int128 p11 = static_cast<unsigned __int128>(a1) * b1;

        out.limbs[0] = static_cast<uint64_t>(p00);
        unsigned __int128 col1 = (p00 >> 64) + static_cast<uint64_t>(p01) + static_cast<uint64_t>(p10);
        out.limbs[1] = static_cast<uint64_t>(col1);
        unsigned __int128 col2 = (col1 >> 64) + (p01 >> 64) + (p10 >> 64) + static_cast<uint64_t>(p11);
        out.limbs[2] = static_cast<uint64_t>(col2);
        unsigned __int128 col3 = (col2 >> 64) + (p11 >> 64);
        out.limbs[3] = static_cast<uint64_t>(col3);
        return out;
    }

    // Floor division by 2^64 (rounding toward -infinity)
    __int128 shr64_floor(bool& overflow) const noexcept {
        overflow = false;
        if (limbs[3] != 0) {
            overflow = true;
            return 0;
        }
        unsigned __int128 mag_q = (static_cast<unsigned __int128>(limbs[2]) << 64) | limbs[1];
        uint64_t rem = limbs[0];
        if (!negative) {
            if (mag_q > static_cast<unsigned __int128>(0x7FFFFFFFFFFFFFFFULL) * (static_cast<unsigned __int128>(1) << 64) + 0xFFFFFFFFFFFFFFFFULL) {
                overflow = true;
                return 0;
            }
            return static_cast<__int128>(mag_q);
        } else {
            if (rem != 0) ++mag_q;
            if (mag_q > static_cast<unsigned __int128>(0x8000000000000000ULL) * (static_cast<unsigned __int128>(1) << 64)) {
                overflow = true;
                return 0;
            }
            if (mag_q == 0) return 0;
            return -static_cast<__int128>(mag_q - 1) - 1;
        }
    }

    // Ceil division by 2^64 (rounding toward +infinity)
    __int128 shr64_ceil(bool& overflow) const noexcept {
        overflow = false;
        if (limbs[3] != 0) {
            overflow = true;
            return 0;
        }
        unsigned __int128 mag_q = (static_cast<unsigned __int128>(limbs[2]) << 64) | limbs[1];
        uint64_t rem = limbs[0];
        if (!negative) {
            if (rem != 0) ++mag_q;
            if (mag_q > static_cast<unsigned __int128>(0x7FFFFFFFFFFFFFFFULL) * (static_cast<unsigned __int128>(1) << 64) + 0xFFFFFFFFFFFFFFFFULL) {
                overflow = true;
                return 0;
            }
            return static_cast<__int128>(mag_q);
        } else {
            if (mag_q > static_cast<unsigned __int128>(0x8000000000000000ULL) * (static_cast<unsigned __int128>(1) << 64)) {
                overflow = true;
                return 0;
            }
            if (mag_q == 0) return 0;
            return -static_cast<__int128>(mag_q - 1) - 1;
        }
    }
};

struct IntervalQ64_64 {
    __int128       lo{0};
    __int128       hi{0};
    IntervalStatus status{IntervalStatus::Valid};

    static constexpr __int128 kOneQ64 = (static_cast<__int128>(1) << 64);

    static IntervalQ64_64 from_ratio(int64_t num, int64_t den) noexcept {
        if (den == 0) return {0, 0, IntervalStatus::TrapDivZero};
        __int128 n = static_cast<__int128>(num);
        __int128 d = static_cast<__int128>(den);
        if (d < 0) { n = -n; d = -d; }
        __int128 scaled = n * kOneQ64;
        // Euclidean floor & exact/ceil rounding for enclosing [num/den]
        __int128 q = scaled / d;
        __int128 r = scaled % d;
        if (r == 0) return {q, q, IntervalStatus::Valid};
        if (scaled >= 0) return {q, q + 1, IntervalStatus::Valid};
        return {q - 1, q, IntervalStatus::Valid};
    }

    static IntervalQ64_64 add_outward(const IntervalQ64_64& a, const IntervalQ64_64& b) noexcept {
        if (a.status != IntervalStatus::Valid) return {0, 0, a.status};
        if (b.status != IntervalStatus::Valid) return {0, 0, b.status};
        __int128 nlo = 0, nhi = 0;
        if (__builtin_add_overflow(a.lo, b.lo, &nlo) || __builtin_add_overflow(a.hi, b.hi, &nhi)) {
            return {0, 0, IntervalStatus::PrecisionExhausted};
        }
        return {nlo, nhi, IntervalStatus::Valid};
    }

    static IntervalQ64_64 sub_outward(const IntervalQ64_64& a, const IntervalQ64_64& b) noexcept {
        if (a.status != IntervalStatus::Valid) return {0, 0, a.status};
        if (b.status != IntervalStatus::Valid) return {0, 0, b.status};
        __int128 nlo = 0, nhi = 0;
        if (__builtin_sub_overflow(a.lo, b.hi, &nlo) || __builtin_sub_overflow(a.hi, b.lo, &nhi)) {
            return {0, 0, IntervalStatus::PrecisionExhausted};
        }
        return {nlo, nhi, IntervalStatus::Valid};
    }

    static IntervalQ64_64 mul_wide256_outward(const IntervalQ64_64& a, const IntervalQ64_64& b) noexcept {
        if (a.status != IntervalStatus::Valid) return {0, 0, a.status};
        if (b.status != IntervalStatus::Valid) return {0, 0, b.status};
        __int128 xs[2]{a.lo, a.hi};
        __int128 ys[2]{b.lo, b.hi};
        bool first = true;
        __int128 best_lo = 0, best_hi = 0;
        for (__int128 xv : xs) {
            for (__int128 yv : ys) {
                WideInt256 w = WideInt256::mul_i128_exact(xv, yv);
                bool ov1 = false, ov2 = false;
                __int128 lo_q = w.shr64_floor(ov1);
                __int128 hi_q = w.shr64_ceil(ov2);
                if (ov1 || ov2) return {0, 0, IntervalStatus::PrecisionExhausted};
                if (first) {
                    best_lo = lo_q;
                    best_hi = hi_q;
                    first = false;
                } else {
                    if (lo_q < best_lo) best_lo = lo_q;
                    if (hi_q > best_hi) best_hi = hi_q;
                }
            }
        }
        return {best_lo, best_hi, IntervalStatus::Valid};
    }

    static IntervalCmpOutcome compare_lt(const IntervalQ64_64& a, const IntervalQ64_64& b) noexcept {
        if (a.hi < b.lo) return IntervalCmpOutcome::DefinitelyTrue;
        if (a.lo >= b.hi) return IntervalCmpOutcome::DefinitelyFalse;
        return IntervalCmpOutcome::IndeterminateOverlap;
    }

    static IntervalQ64_64 hull_join(const IntervalQ64_64& a, const IntervalQ64_64& b) noexcept {
        if (a.status != IntervalStatus::Valid || b.status != IntervalStatus::Valid) {
            return {0, 0, IntervalStatus::PrecisionExhausted};
        }
        return {std::min(a.lo, b.lo), std::max(a.hi, b.hi), IntervalStatus::Valid};
    }

    double width_real() const noexcept {
        if (status != IntervalStatus::Valid) return -1.0;
        __int128 w = hi - lo;
        return static_cast<double>(w) / 18446744073709551616.0;
    }
};

// Lightweight big-unsigned arithmetic for ExactRat bit-complexity audit ((3/2)^T)
struct BigUInt {
    std::vector<uint32_t> d{}; // base 2^32 little-endian

    static BigUInt from_u64(uint64_t v) {
        BigUInt r;
        while (v > 0) {
            r.d.push_back(static_cast<uint32_t>(v & 0xFFFFFFFFULL));
            v >>= 32;
        }
        return r;
    }

    uint64_t bit_length() const noexcept {
        if (d.empty()) return 1;
        uint32_t top = d.back();
        uint64_t b = 32ULL * (d.size() - 1);
        while (top > 0) { top >>= 1; ++b; }
        return b;
    }

    static BigUInt mul_u32(const BigUInt& a, uint32_t m, uint64_t& bit_ops) {
        if (a.d.empty() || m == 0) return {};
        BigUInt r;
        r.d.resize(a.d.size(), 0u);
        uint64_t carry = 0;
        for (size_t i = 0; i < a.d.size(); ++i) {
            uint64_t cur = static_cast<uint64_t>(a.d[i]) * m + carry;
            r.d[i] = static_cast<uint32_t>(cur & 0xFFFFFFFFULL);
            carry = cur >> 32;
            bit_ops += 32ULL;
        }
        if (carry > 0) r.d.push_back(static_cast<uint32_t>(carry));
        return r;
    }
};

struct RatComplexityLedger {
    uint64_t alu_steps{0};
    uint64_t bit_ops{0};
    uint64_t output_bit_len{0};
    uint64_t peak_ram_bytes{0};
    bool     is_symbolic_power{false};
};

} // namespace fn_exp

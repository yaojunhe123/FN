#pragma once

#include "sha256_util.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace fn_shared {

enum class DslTier : uint8_t {
    Core11   = 0,
    Memory15 = 1,
};

enum class CarrierTag : uint8_t {
    Int128         = 0,
    ModM           = 1,
    ExactRat       = 2,
    IntervalQ64_64 = 3,
    TypeVar        = 4, // Abstract polymorphic schema carrier variable
};

enum class ExecStatus : uint8_t {
    Ok                     = 0,
    TrapOverflow           = 1,
    TrapFuel               = 2,
    TrapVariant            = 3,
    TrapInvalid            = 4,
    TrapOutOfBounds        = 5,
    TrapTierViolation      = 6,
    TrapDivZero            = 7,
    TrapInvalidModulus     = 8,
    TrapPrecisionExhausted = 9,
};

inline const char* exec_status_name(ExecStatus s) noexcept {
    switch (s) {
        case ExecStatus::Ok: return "Ok";
        case ExecStatus::TrapOverflow: return "TrapOverflow";
        case ExecStatus::TrapFuel: return "TrapFuel";
        case ExecStatus::TrapVariant: return "TrapVariant";
        case ExecStatus::TrapInvalid: return "TrapInvalid";
        case ExecStatus::TrapOutOfBounds: return "TrapOutOfBounds";
        case ExecStatus::TrapTierViolation: return "TrapTierViolation";
        case ExecStatus::TrapDivZero: return "TrapDivZero";
        case ExecStatus::TrapInvalidModulus: return "TrapInvalidModulus";
        case ExecStatus::TrapPrecisionExhausted: return "TrapPrecisionExhausted";
    }
    return "TrapUnknown";
}

enum class IntervalStatus : uint8_t {
    Valid              = 0,
    PrecisionExhausted = 1,
    TrapDivZero        = 2,
    TrapDomain         = 3,
};

enum class IntervalCmpOutcome : uint8_t {
    DefinitelyFalse      = 0,
    DefinitelyTrue       = 1,
    IndeterminateOverlap = 2,
};

enum class ObsConsistency : uint8_t {
    Unchecked           = 0,
    SingleValued        = 1,
    InsufficientObs     = 2,
    MultiBranchConflict = 3,
};

inline constexpr __int128 kI128Min =
    static_cast<__int128>(static_cast<unsigned __int128>(1) << 127);
inline constexpr __int128 kI128Max =
    static_cast<__int128>((static_cast<unsigned __int128>(1) << 127) - 1u);

inline std::optional<__int128> checked_add_i128(__int128 a, __int128 b) noexcept {
    __int128 out = 0;
    if (__builtin_add_overflow(a, b, &out)) return std::nullopt;
    return out;
}

inline std::optional<__int128> checked_sub_i128(__int128 a, __int128 b) noexcept {
    __int128 out = 0;
    if (__builtin_sub_overflow(a, b, &out)) return std::nullopt;
    return out;
}

inline std::optional<__int128> checked_mul_i128(__int128 a, __int128 b) noexcept {
    __int128 out = 0;
    if (__builtin_mul_overflow(a, b, &out)) return std::nullopt;
    return out;
}

inline std::optional<__int128> checked_ediv_i128(__int128 a, __int128 b) noexcept {
    if (b == 0) return __int128{0};
    if (a == kI128Min && b == -1) return std::nullopt;
    __int128 q = a / b;
    __int128 r = a % b;
    if (r < 0) q += (b > 0) ? -1 : 1;
    return q;
}

inline std::optional<__int128> checked_emod_i128(__int128 a, __int128 b) noexcept {
    if (b == 0) return __int128{0};
    if (a == kI128Min && b == -1) return std::nullopt;
    __int128 r = a % b;
    if (r < 0) {
        __int128 abs_b = (b < 0) ? -b : b;
        r += abs_b;
    }
    return r;
}

inline __int128 floor_shr_i128(__int128 a, __int128 sh) noexcept {
    if (sh <= 0) return a;
    if (sh >= 127) return (a < 0) ? -1 : 0;
    uint32_t s = static_cast<uint32_t>(sh);
    if (a >= 0) return a >> s;
    unsigned __int128 ua = static_cast<unsigned __int128>(-(a + 1)) + 1u;
    unsigned __int128 q = (ua + ((static_cast<unsigned __int128>(1) << s) - 1u)) >> s;
    if (q == 0) return 0;
    return -static_cast<__int128>(q - 1u) - 1;
}

// ============================================================================
// WideInt256 (4 little-endian 64-bit limbs + sign)
// ============================================================================
struct WideInt256 {
    std::array<uint64_t, 4> limbs{};
    bool negative{false};

    bool is_zero() const noexcept {
        return limbs[0] == 0 && limbs[1] == 0 && limbs[2] == 0 && limbs[3] == 0;
    }

    static int cmp_mag(const WideInt256& a, const WideInt256& b) noexcept {
        for (int i = 3; i >= 0; --i) {
            if (a.limbs[static_cast<size_t>(i)] < b.limbs[static_cast<size_t>(i)]) return -1;
            if (a.limbs[static_cast<size_t>(i)] > b.limbs[static_cast<size_t>(i)]) return 1;
        }
        return 0;
    }

    static WideInt256 add_mag(const WideInt256& a, const WideInt256& b, bool& carry_out) noexcept {
        WideInt256 r;
        unsigned __int128 c = 0;
        for (size_t i = 0; i < 4u; ++i) {
            unsigned __int128 s = static_cast<unsigned __int128>(a.limbs[i]) +
                                  static_cast<unsigned __int128>(b.limbs[i]) + c;
            r.limbs[i] = static_cast<uint64_t>(s);
            c = s >> 64;
        }
        carry_out = (c != 0);
        return r;
    }

    static WideInt256 sub_mag(const WideInt256& a, const WideInt256& b) noexcept {
        // Assumes a >= b
        WideInt256 r;
        uint64_t borrow = 0;
        for (size_t i = 0; i < 4u; ++i) {
            unsigned __int128 av = a.limbs[i];
            unsigned __int128 bv = static_cast<unsigned __int128>(b.limbs[i]) + borrow;
            if (av >= bv) {
                r.limbs[i] = static_cast<uint64_t>(av - bv);
                borrow = 0;
            } else {
                r.limbs[i] = static_cast<uint64_t>((static_cast<unsigned __int128>(1) << 64) + av - bv);
                borrow = 1;
            }
        }
        return r;
    }

    static WideInt256 from_i128(__int128 v) noexcept {
        WideInt256 w;
        if (v == 0) return w;
        w.negative = (v < 0);
        unsigned __int128 uv = (v < 0)
            ? (static_cast<unsigned __int128>(-(v + 1)) + 1u)
            : static_cast<unsigned __int128>(v);
        w.limbs[0] = static_cast<uint64_t>(uv);
        w.limbs[1] = static_cast<uint64_t>(uv >> 64);
        return w;
    }

    static WideInt256 mul_i128_exact(__int128 a, __int128 b) noexcept {
        WideInt256 out;
        if (a == 0 || b == 0) return out;
        out.negative = ((a < 0) != (b < 0));
        unsigned __int128 ua = (a < 0)
            ? (static_cast<unsigned __int128>(-(a + 1)) + 1u)
            : static_cast<unsigned __int128>(a);
        unsigned __int128 ub = (b < 0)
            ? (static_cast<unsigned __int128>(-(b + 1)) + 1u)
            : static_cast<unsigned __int128>(b);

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

    static uint64_t mod_u256_u64(const std::array<uint64_t, 4>& limbs_in, uint64_t m) noexcept {
        if (m == 0) return 0;
        unsigned __int128 rem = 0;
        for (int i = 3; i >= 0; --i) {
            unsigned __int128 cur = (rem << 64) | limbs_in[static_cast<size_t>(i)];
            rem = cur % m;
        }
        return static_cast<uint64_t>(rem);
    }

    __int128 shr64_floor(bool& overflow) const noexcept {
        overflow = false;
        if (limbs[3] != 0) {
            overflow = true;
            return 0;
        }
        unsigned __int128 mag_q = (static_cast<unsigned __int128>(limbs[2]) << 64) | limbs[1];
        uint64_t rem = limbs[0];
        static constexpr unsigned __int128 kMaxPos =
            (static_cast<unsigned __int128>(0x7FFFFFFFFFFFFFFFULL) << 64) | 0xFFFFFFFFFFFFFFFFULL;
        static constexpr unsigned __int128 kMaxNegMag =
            static_cast<unsigned __int128>(1) << 127;
        if (!negative || (mag_q == 0 && rem == 0)) {
            if (mag_q > kMaxPos) { overflow = true; return 0; }
            return static_cast<__int128>(mag_q);
        }
        if (rem != 0) {
            if (mag_q == std::numeric_limits<unsigned __int128>::max()) { overflow = true; return 0; }
            ++mag_q;
        }
        if (mag_q > kMaxNegMag) { overflow = true; return 0; }
        if (mag_q == 0) return 0;
        return -static_cast<__int128>(mag_q - 1u) - 1;
    }

    __int128 shr64_ceil(bool& overflow) const noexcept {
        overflow = false;
        if (limbs[3] != 0) {
            overflow = true;
            return 0;
        }
        unsigned __int128 mag_q = (static_cast<unsigned __int128>(limbs[2]) << 64) | limbs[1];
        uint64_t rem = limbs[0];
        static constexpr unsigned __int128 kMaxPos =
            (static_cast<unsigned __int128>(0x7FFFFFFFFFFFFFFFULL) << 64) | 0xFFFFFFFFFFFFFFFFULL;
        static constexpr unsigned __int128 kMaxNegMag =
            static_cast<unsigned __int128>(1) << 127;
        if (!negative || (mag_q == 0 && rem == 0)) {
            if (rem != 0) {
                if (mag_q == std::numeric_limits<unsigned __int128>::max()) { overflow = true; return 0; }
                ++mag_q;
            }
            if (mag_q > kMaxPos) { overflow = true; return 0; }
            return static_cast<__int128>(mag_q);
        }
        if (mag_q > kMaxNegMag) { overflow = true; return 0; }
        if (mag_q == 0) return 0;
        return -static_cast<__int128>(mag_q - 1u) - 1;
    }

    // Integer floor/ceil sqrt of a non-negative 256-bit number (bit-by-bit shift-and-subtract)
    static std::pair<unsigned __int128, bool> isqrt_u256(const WideInt256& n) noexcept {
        // Returns {floor(sqrt(n)), is_exact_square}
        std::array<uint64_t, 4> rem{};
        unsigned __int128 root = 0;
        for (int pair = 127; pair >= 0; --pair) {
            int limb_idx = pair / 32;
            int bit_off = (pair % 32) * 2;
            uint64_t two_bits = (n.limbs[static_cast<size_t>(limb_idx)] >> bit_off) & 3ULL;
            uint64_t carry = two_bits;
            for (size_t i = 0; i < 4u; ++i) {
                uint64_t next_c = rem[i] >> 62;
                rem[i] = (rem[i] << 2) | carry;
                carry = next_c;
            }
            root <<= 1;
            unsigned __int128 cand = (root << 1) | 1u;
            bool ge = (rem[3] > 0 || rem[2] > 0);
            unsigned __int128 rem_lo = (static_cast<unsigned __int128>(rem[1]) << 64) | rem[0];
            if (!ge && rem_lo >= cand) ge = true;
            if (ge) {
                unsigned __int128 c0 = cand;
                uint64_t b = 0;
                auto sub_limb = [&](size_t idx, uint64_t v) {
                    unsigned __int128 av = rem[idx];
                    unsigned __int128 bv = static_cast<unsigned __int128>(v) + b;
                    if (av >= bv) { rem[idx] = static_cast<uint64_t>(av - bv); b = 0; }
                    else { rem[idx] = static_cast<uint64_t>((static_cast<unsigned __int128>(1) << 64) + av - bv); b = 1; }
                };
                sub_limb(0, static_cast<uint64_t>(c0));
                sub_limb(1, static_cast<uint64_t>(c0 >> 64));
                sub_limb(2, 0ULL);
                sub_limb(3, 0ULL);
                root |= 1u;
            }
        }
        bool exact = (rem[0] == 0 && rem[1] == 0 && rem[2] == 0 && rem[3] == 0);
        return {root, exact};
    }
};

// ============================================================================
// Arbitrary-precision BigUInt (base 2^32 little-endian) + reduced ExactRat
// ============================================================================
struct BigUInt {
    std::vector<uint32_t> limbs{};

    void trim() noexcept {
        while (!limbs.empty() && limbs.back() == 0u) limbs.pop_back();
    }

    bool is_zero() const noexcept { return limbs.empty(); }

    size_t bit_length() const noexcept {
        if (limbs.empty()) return 0u;
        uint32_t top = limbs.back();
        size_t bits = (limbs.size() - 1u) * 32u;
        while (top > 0u) {
            ++bits;
            top >>= 1;
        }
        return bits;
    }

    bool operator==(const BigUInt& o) const noexcept = default;

    static BigUInt from_u64(uint64_t v) {
        BigUInt r;
        if (v == 0u) return r;
        r.limbs.push_back(static_cast<uint32_t>(v & 0xFFFFFFFFULL));
        uint32_t hi = static_cast<uint32_t>(v >> 32);
        if (hi != 0u) r.limbs.push_back(hi);
        return r;
    }

    static BigUInt from_u128(unsigned __int128 v) {
        BigUInt r;
        while (v > 0u) {
            r.limbs.push_back(static_cast<uint32_t>(v & 0xFFFFFFFFULL));
            v >>= 32;
        }
        return r;
    }

    static int cmp(const BigUInt& a, const BigUInt& b) noexcept {
        if (a.limbs.size() != b.limbs.size()) return (a.limbs.size() < b.limbs.size()) ? -1 : 1;
        for (size_t i = a.limbs.size(); i > 0u; --i) {
            uint32_t av = a.limbs[i - 1u], bv = b.limbs[i - 1u];
            if (av != bv) return (av < bv) ? -1 : 1;
        }
        return 0;
    }

    static BigUInt add(const BigUInt& a, const BigUInt& b) {
        BigUInt r;
        size_t n = std::max(a.limbs.size(), b.limbs.size());
        r.limbs.resize(n, 0u);
        uint64_t c = 0;
        for (size_t i = 0; i < n; ++i) {
            uint64_t s = c + (i < a.limbs.size() ? a.limbs[i] : 0u) + (i < b.limbs.size() ? b.limbs[i] : 0u);
            r.limbs[i] = static_cast<uint32_t>(s & 0xFFFFFFFFULL);
            c = s >> 32;
        }
        if (c > 0) r.limbs.push_back(static_cast<uint32_t>(c));
        return r;
    }

    static BigUInt sub(const BigUInt& a, const BigUInt& b) {
        // Requires a >= b
        BigUInt r;
        r.limbs.resize(a.limbs.size(), 0u);
        uint64_t borrow = 0;
        for (size_t i = 0; i < a.limbs.size(); ++i) {
            uint64_t av = a.limbs[i];
            uint64_t bv = (i < b.limbs.size() ? b.limbs[i] : 0u) + borrow;
            if (av >= bv) {
                r.limbs[i] = static_cast<uint32_t>(av - bv);
                borrow = 0;
            } else {
                r.limbs[i] = static_cast<uint32_t>((1ULL << 32) + av - bv);
                borrow = 1;
            }
        }
        r.trim();
        return r;
    }

    static BigUInt mul(const BigUInt& a, const BigUInt& b) {
        if (a.is_zero() || b.is_zero()) return BigUInt{};
        BigUInt r;
        r.limbs.assign(a.limbs.size() + b.limbs.size(), 0u);
        for (size_t i = 0; i < a.limbs.size(); ++i) {
            uint64_t carry = 0;
            for (size_t j = 0; j < b.limbs.size(); ++j) {
                uint64_t cur = static_cast<uint64_t>(r.limbs[i + j]) +
                               static_cast<uint64_t>(a.limbs[i]) * static_cast<uint64_t>(b.limbs[j]) +
                               carry;
                r.limbs[i + j] = static_cast<uint32_t>(cur & 0xFFFFFFFFULL);
                carry = cur >> 32;
            }
            if (carry > 0) r.limbs[i + b.limbs.size()] += static_cast<uint32_t>(carry);
        }
        r.trim();
        return r;
    }

    void shl1_add_bit(uint32_t bit) {
        uint64_t carry = bit & 1u;
        for (size_t i = 0; i < limbs.size(); ++i) {
            uint64_t cur = (static_cast<uint64_t>(limbs[i]) << 1) | carry;
            limbs[i] = static_cast<uint32_t>(cur & 0xFFFFFFFFULL);
            carry = cur >> 32;
        }
        if (carry > 0) limbs.push_back(static_cast<uint32_t>(carry));
    }

    void set_bit(size_t pos) {
        size_t w = pos / 32u;
        size_t b = pos % 32u;
        if (limbs.size() <= w) limbs.resize(w + 1u, 0u);
        limbs[w] |= (1u << b);
    }

    uint32_t get_bit(size_t pos) const noexcept {
        size_t w = pos / 32u;
        size_t b = pos % 32u;
        if (w >= limbs.size()) return 0u;
        return (limbs[w] >> b) & 1u;
    }

    static std::pair<BigUInt, BigUInt> divmod(const BigUInt& a, const BigUInt& b) {
        if (b.is_zero()) throw std::runtime_error("BigUInt division by zero");
        int c = cmp(a, b);
        if (c < 0) return {BigUInt{}, a};
        if (c == 0) return {from_u64(1u), BigUInt{}};
        BigUInt q, rem;
        size_t nbits = a.bit_length();
        for (size_t i = nbits; i > 0u; --i) {
            size_t bit_idx = i - 1u;
            rem.shl1_add_bit(a.get_bit(bit_idx));
            if (cmp(rem, b) >= 0) {
                rem = sub(rem, b);
                q.set_bit(bit_idx);
            }
        }
        q.trim();
        rem.trim();
        return {q, rem};
    }

    static BigUInt gcd(BigUInt a, BigUInt b) {
        while (!b.is_zero()) {
            auto dm = divmod(a, b);
            a = std::move(b);
            b = std::move(dm.second);
        }
        return a;
    }

    std::string to_hex_str() const {
        if (limbs.empty()) return "0x0";
        static constexpr char kHex[] = "0123456789abcdef";
        std::string s = "0x";
        for (size_t i = limbs.size(); i > 0u; --i) {
            uint32_t v = limbs[i - 1u];
            if (i == limbs.size()) {
                bool started = false;
                for (int sh = 28; sh >= 0; sh -= 4) {
                    uint32_t nib = (v >> sh) & 0xFu;
                    if (nib != 0 || started || sh == 0) {
                        started = true;
                        s.push_back(kHex[nib]);
                    }
                }
            } else {
                for (int sh = 28; sh >= 0; sh -= 4) s.push_back(kHex[(v >> sh) & 0xFu]);
            }
        }
        return s;
    }
};

struct RatBitMetrics {
    uint64_t num_bits{0};
    uint64_t den_bits{0};
    uint64_t total_kraft_bits{0};
    uint64_t ram_bytes{0};
};

struct ExactRat {
    int8_t sign{0}; // -1, 0, +1
    BigUInt num{};
    BigUInt den{BigUInt::from_u64(1u)};

    bool operator==(const ExactRat& o) const noexcept = default;

    static ExactRat zero() { return ExactRat{0, BigUInt{}, BigUInt::from_u64(1u)}; }

    static ExactRat from_i128(__int128 n, __int128 d = 1) {
        if (d == 0) throw std::runtime_error("ExactRat zero denominator");
        if (n == 0) return zero();
        bool neg = ((n < 0) != (d < 0));
        unsigned __int128 un = (n < 0) ? (static_cast<unsigned __int128>(-(n + 1)) + 1u) : static_cast<unsigned __int128>(n);
        unsigned __int128 ud = (d < 0) ? (static_cast<unsigned __int128>(-(d + 1)) + 1u) : static_cast<unsigned __int128>(d);
        ExactRat r;
        r.sign = neg ? -1 : 1;
        r.num = BigUInt::from_u128(un);
        r.den = BigUInt::from_u128(ud);
        r.normalize();
        return r;
    }

    void normalize() {
        num.trim();
        den.trim();
        if (den.is_zero()) throw std::runtime_error("ExactRat zero denominator");
        if (num.is_zero()) {
            sign = 0;
            den = BigUInt::from_u64(1u);
            return;
        }
        if (sign == 0) sign = 1;
        BigUInt g = BigUInt::gcd(num, den);
        if (BigUInt::cmp(g, BigUInt::from_u64(1u)) > 0) {
            num = BigUInt::divmod(num, g).first;
            den = BigUInt::divmod(den, g).first;
        }
    }

    static ExactRat add(const ExactRat& a, const ExactRat& b) {
        if (a.sign == 0) return b;
        if (b.sign == 0) return a;
        BigUInt ad = BigUInt::mul(a.num, b.den);
        BigUInt bc = BigUInt::mul(b.num, a.den);
        ExactRat r;
        r.den = BigUInt::mul(a.den, b.den);
        if (a.sign == b.sign) {
            r.sign = a.sign;
            r.num = BigUInt::add(ad, bc);
        } else {
            int c = BigUInt::cmp(ad, bc);
            if (c == 0) return zero();
            if (c > 0) {
                r.sign = a.sign;
                r.num = BigUInt::sub(ad, bc);
            } else {
                r.sign = b.sign;
                r.num = BigUInt::sub(bc, ad);
            }
        }
        r.normalize();
        return r;
    }

    static ExactRat sub(const ExactRat& a, const ExactRat& b) {
        ExactRat nb = b;
        nb.sign = static_cast<int8_t>(-nb.sign);
        return add(a, nb);
    }

    static ExactRat mul(const ExactRat& a, const ExactRat& b) {
        if (a.sign == 0 || b.sign == 0) return zero();
        ExactRat r;
        r.sign = static_cast<int8_t>(a.sign * b.sign);
        r.num = BigUInt::mul(a.num, b.num);
        r.den = BigUInt::mul(a.den, b.den);
        r.normalize();
        return r;
    }

    static std::optional<ExactRat> div(const ExactRat& a, const ExactRat& b) {
        if (b.sign == 0) return std::nullopt;
        if (a.sign == 0) return zero();
        ExactRat r;
        r.sign = static_cast<int8_t>(a.sign * b.sign);
        r.num = BigUInt::mul(a.num, b.den);
        r.den = BigUInt::mul(a.den, b.num);
        r.normalize();
        return r;
    }

    static int cmp(const ExactRat& a, const ExactRat& b) {
        if (a.sign != b.sign) return (a.sign < b.sign) ? -1 : 1;
        if (a.sign == 0) return 0;
        BigUInt ad = BigUInt::mul(a.num, b.den);
        BigUInt bc = BigUInt::mul(b.num, a.den);
        int c = BigUInt::cmp(ad, bc);
        return (a.sign > 0) ? c : -c;
    }

    RatBitMetrics bit_metrics() const noexcept {
        uint64_t nb = std::max<uint64_t>(1u, num.bit_length());
        uint64_t db = std::max<uint64_t>(1u, den.bit_length());
        uint64_t kb = 2u + (2u * (64u - 0u)); // prefix header estimate bounded below
        auto elias_bits = [](uint64_t x) -> uint64_t {
            if (x == 0u) return 1u;
            uint64_t l = 0u;
            uint64_t t = x;
            while (t > 1u) { ++l; t >>= 1; }
            return 2u * l + 1u;
        };
        kb = 2u + elias_bits(nb) + elias_bits(db) + nb + db;
        uint64_t ram = static_cast<uint64_t>(num.limbs.size() + den.limbs.size()) * 4u + 16u;
        return {nb, db, kb, ram};
    }

    std::string to_string() const {
        if (sign == 0) return "0";
        std::string out = (sign < 0) ? "-" : "";
        out += num.to_hex_str();
        out += "/";
        out += den.to_hex_str();
        return out;
    }
};

// ============================================================================
// ModM Arithmetic (exact canonical modulo m >= 1)
// ============================================================================
struct ModMOps {
    static std::optional<uint64_t> norm(__int128 x, uint64_t m) noexcept {
        if (m == 0u) return std::nullopt;
        __int128 mod = static_cast<__int128>(m);
        __int128 r = x % mod;
        if (r < 0) r += mod;
        return static_cast<uint64_t>(r);
    }

    static std::optional<uint64_t> add(__int128 a, __int128 b, uint64_t m) noexcept {
        auto na = norm(a, m);
        auto nb = norm(b, m);
        if (!na || !nb) return std::nullopt;
        unsigned __int128 s = static_cast<unsigned __int128>(*na) + static_cast<unsigned __int128>(*nb);
        return static_cast<uint64_t>(s % m);
    }

    static std::optional<uint64_t> sub(__int128 a, __int128 b, uint64_t m) noexcept {
        auto na = norm(a, m);
        auto nb = norm(b, m);
        if (!na || !nb) return std::nullopt;
        uint64_t d = (*na >= *nb) ? (*na - *nb) : (m - (*nb - *na));
        return d;
    }

    static std::optional<uint64_t> mul(__int128 a, __int128 b, uint64_t m) noexcept {
        auto na = norm(a, m);
        auto nb = norm(b, m);
        if (!na || !nb) return std::nullopt;
        unsigned __int128 p = static_cast<unsigned __int128>(*na) * static_cast<unsigned __int128>(*nb);
        return static_cast<uint64_t>(p % m);
    }

    static std::optional<uint64_t> div(__int128 a, __int128 b, uint64_t m, ExecStatus& st) noexcept {
        auto na = norm(a, m);
        auto nb = norm(b, m);
        if (!na || !nb) { st = ExecStatus::TrapInvalidModulus; return std::nullopt; }
        if (*nb == 0u) { st = ExecStatus::TrapDivZero; return std::nullopt; }
        // Extended Euclidean inverse of *nb mod m
        __int128 t = 0, newt = 1;
        __int128 r = static_cast<__int128>(m), newr = static_cast<__int128>(*nb);
        while (newr != 0) {
            __int128 q = r / newr;
            __int128 nt = t - q * newt; t = newt; newt = nt;
            __int128 nr = r - q * newr; r = newr; newr = nr;
        }
        if (r != 1) { st = ExecStatus::TrapDivZero; return std::nullopt; }
        if (t < 0) t += static_cast<__int128>(m);
        st = ExecStatus::Ok;
        return mul(*na, static_cast<uint64_t>(t), m);
    }
};

// ============================================================================
// Outward-Rounded Interval Q64.64 (Overflow Bugs Fixed!)
// ============================================================================
struct IntervalQ64_64 {
    __int128       lo{0};
    __int128       hi{0};
    IntervalStatus status{IntervalStatus::Valid};

    static constexpr __int128 kOneQ64 = (static_cast<__int128>(1) << 64);

    static IntervalQ64_64 from_i64(int64_t v) noexcept {
        return IntervalQ64_64{static_cast<__int128>(v) * kOneQ64, static_cast<__int128>(v) * kOneQ64, IntervalStatus::Valid};
    }

    static IntervalQ64_64 from_i128_exact(__int128 v) noexcept {
        // Represents integer v in Q64.64 if v * 2^64 fits in signed i128: v in [-2^63, 2^63 - 1]
        if (v < static_cast<__int128>(std::numeric_limits<int64_t>::min()) ||
            v > static_cast<__int128>(std::numeric_limits<int64_t>::max())) {
            return {0, 0, IntervalStatus::PrecisionExhausted};
        }
        __int128 scaled = v << 64;
        return {scaled, scaled, IntervalStatus::Valid};
    }

    static IntervalQ64_64 from_ratio(int64_t num, int64_t den) noexcept {
        if (den == 0) return {0, 0, IntervalStatus::TrapDivZero};
        if (num == 0) return {0, 0, IntervalStatus::Valid};
        bool neg = ((num < 0) != (den < 0));
        unsigned __int128 un = (num < 0)
            ? (static_cast<unsigned __int128>(-(static_cast<__int128>(num) + 1)) + 1u)
            : static_cast<unsigned __int128>(num);
        unsigned __int128 ud = (den < 0)
            ? (static_cast<unsigned __int128>(-(static_cast<__int128>(den) + 1)) + 1u)
            : static_cast<unsigned __int128>(den);
        // Compute (un * 2^64) / ud accurately via WideInt256 when un >= 2^64 is never true for int64,
        // wait: un = 2^63 -> un << 64 = 2^127, fits in unsigned __int128!
        unsigned __int128 scaled = un << 64;
        unsigned __int128 uq = scaled / ud;
        unsigned __int128 urem = scaled % ud;
        static constexpr unsigned __int128 kMaxPosI128 =
            (static_cast<unsigned __int128>(0x7FFFFFFFFFFFFFFFULL) << 64) | 0xFFFFFFFFFFFFFFFFULL;
        static constexpr unsigned __int128 kMaxNegMagI128 =
            static_cast<unsigned __int128>(1) << 127;

        auto to_signed_pos = [&](unsigned __int128 v, bool& ov) -> __int128 {
            if (v > kMaxPosI128) { ov = true; return 0; }
            return static_cast<__int128>(v);
        };
        auto to_signed_neg = [&](unsigned __int128 v, bool& ov) -> __int128 {
            if (v > kMaxNegMagI128) { ov = true; return 0; }
            if (v == 0) return 0;
            return -static_cast<__int128>(v - 1u) - 1;
        };

        bool ov1 = false, ov2 = false;
        if (!neg) {
            unsigned __int128 uhi = (urem == 0) ? uq : (uq + 1u);
            if (urem != 0 && uhi == 0) return {0, 0, IntervalStatus::PrecisionExhausted};
            __int128 slo = to_signed_pos(uq, ov1);
            __int128 shi = to_signed_pos(uhi, ov2);
            if (ov1 || ov2) return {0, 0, IntervalStatus::PrecisionExhausted};
            return {slo, shi, IntervalStatus::Valid};
        } else {
            unsigned __int128 ulo_mag = (urem == 0) ? uq : (uq + 1u);
            if (urem != 0 && ulo_mag == 0) return {0, 0, IntervalStatus::PrecisionExhausted};
            __int128 slo = to_signed_neg(ulo_mag, ov1);
            __int128 shi = to_signed_neg(uq, ov2);
            if (ov1 || ov2) return {0, 0, IntervalStatus::PrecisionExhausted};
            return {slo, shi, IntervalStatus::Valid};
        }
    }

    static IntervalQ64_64 add_outward(const IntervalQ64_64& a, const IntervalQ64_64& b) noexcept {
        if (a.status != IntervalStatus::Valid) return a;
        if (b.status != IntervalStatus::Valid) return b;
        __int128 lo_out = 0, hi_out = 0;
        if (__builtin_add_overflow(a.lo, b.lo, &lo_out) || __builtin_add_overflow(a.hi, b.hi, &hi_out)) {
            return {0, 0, IntervalStatus::PrecisionExhausted};
        }
        return {lo_out, hi_out, IntervalStatus::Valid};
    }

    static IntervalQ64_64 sub_outward(const IntervalQ64_64& a, const IntervalQ64_64& b) noexcept {
        if (a.status != IntervalStatus::Valid) return a;
        if (b.status != IntervalStatus::Valid) return b;
        __int128 lo_out = 0, hi_out = 0;
        if (__builtin_sub_overflow(a.lo, b.hi, &lo_out) || __builtin_sub_overflow(a.hi, b.lo, &hi_out)) {
            return {0, 0, IntervalStatus::PrecisionExhausted};
        }
        return {lo_out, hi_out, IntervalStatus::Valid};
    }

    static IntervalQ64_64 mul_wide256_outward(const IntervalQ64_64& a, const IntervalQ64_64& b) noexcept {
        if (a.status != IntervalStatus::Valid) return a;
        if (b.status != IntervalStatus::Valid) return b;
        const std::array<__int128, 4> corners_a{a.lo, a.lo, a.hi, a.hi};
        const std::array<__int128, 4> corners_b{b.lo, b.hi, b.lo, b.hi};
        __int128 out_lo = kI128Max;
        __int128 out_hi = kI128Min;
        for (size_t i = 0; i < 4u; ++i) {
            WideInt256 p = WideInt256::mul_i128_exact(corners_a[i], corners_b[i]);
            bool ov1 = false, ov2 = false;
            __int128 fl = p.shr64_floor(ov1);
            __int128 cl = p.shr64_ceil(ov2);
            if (ov1 || ov2) return {0, 0, IntervalStatus::PrecisionExhausted};
            if (fl < out_lo) out_lo = fl;
            if (cl > out_hi) out_hi = cl;
        }
        return {out_lo, out_hi, IntervalStatus::Valid};
    }

    static IntervalQ64_64 div_outward(const IntervalQ64_64& a, const IntervalQ64_64& b) noexcept {
        if (a.status != IntervalStatus::Valid) return a;
        if (b.status != IntervalStatus::Valid) return b;
        if (b.lo <= 0 && b.hi >= 0) return {0, 0, IntervalStatus::TrapDivZero};
        // Exact integer numerator shifted left 64 via BigUInt division for complete outward soundness
        auto div_pair = [&](__int128 num_q64, __int128 den_q64, bool& ok, __int128& lo_r, __int128& hi_r) {
            if (num_q64 == 0) { lo_r = 0; hi_r = 0; ok = true; return; }
            bool neg = ((num_q64 < 0) != (den_q64 < 0));
            unsigned __int128 un = (num_q64 < 0) ? (static_cast<unsigned __int128>(-(num_q64 + 1)) + 1u) : static_cast<unsigned __int128>(num_q64);
            unsigned __int128 ud = (den_q64 < 0) ? (static_cast<unsigned __int128>(-(den_q64 + 1)) + 1u) : static_cast<unsigned __int128>(den_q64);
            BigUInt bn = BigUInt::mul(BigUInt::from_u128(un), BigUInt::from_u128(static_cast<unsigned __int128>(1) << 64));
            BigUInt bd = BigUInt::from_u128(ud);
            auto [bq, brem] = BigUInt::divmod(bn, bd);
            if (bq.limbs.size() > 4u) { ok = false; return; }
            unsigned __int128 uq = 0;
            for (size_t i = 0; i < bq.limbs.size(); ++i) {
                uq |= (static_cast<unsigned __int128>(bq.limbs[i]) << (i * 32u));
            }
            static constexpr unsigned __int128 kMaxPosI128 =
                (static_cast<unsigned __int128>(0x7FFFFFFFFFFFFFFFULL) << 64) | 0xFFFFFFFFFFFFFFFFULL;
            static constexpr unsigned __int128 kMaxNegMagI128 = static_cast<unsigned __int128>(1) << 127;
            bool has_rem = !brem.is_zero();
            if (!neg) {
                unsigned __int128 uhi = has_rem ? (uq + 1u) : uq;
                if ((has_rem && uhi == 0) || uhi > kMaxPosI128) { ok = false; return; }
                lo_r = static_cast<__int128>(uq);
                hi_r = static_cast<__int128>(uhi);
            } else {
                unsigned __int128 ulo_mag = has_rem ? (uq + 1u) : uq;
                if ((has_rem && ulo_mag == 0) || ulo_mag > kMaxNegMagI128) { ok = false; return; }
                lo_r = (ulo_mag == 0) ? 0 : (-static_cast<__int128>(ulo_mag - 1u) - 1);
                hi_r = (uq == 0) ? 0 : (-static_cast<__int128>(uq - 1u) - 1);
            }
            ok = true;
        };
        const std::array<__int128, 4> ca{a.lo, a.lo, a.hi, a.hi};
        const std::array<__int128, 4> cb{b.lo, b.hi, b.lo, b.hi};
        __int128 out_lo = kI128Max, out_hi = kI128Min;
        for (size_t i = 0; i < 4u; ++i) {
            bool ok = false;
            __int128 fl = 0, cl = 0;
            div_pair(ca[i], cb[i], ok, fl, cl);
            if (!ok) return {0, 0, IntervalStatus::PrecisionExhausted};
            if (fl < out_lo) out_lo = fl;
            if (cl > out_hi) out_hi = cl;
        }
        return {out_lo, out_hi, IntervalStatus::Valid};
    }

    static IntervalCmpOutcome cmp_lt(const IntervalQ64_64& a, const IntervalQ64_64& b) noexcept {
        if (a.hi < b.lo) return IntervalCmpOutcome::DefinitelyTrue;
        if (a.lo >= b.hi) return IntervalCmpOutcome::DefinitelyFalse;
        return IntervalCmpOutcome::IndeterminateOverlap;
    }

    static IntervalCmpOutcome cmp_le(const IntervalQ64_64& a, const IntervalQ64_64& b) noexcept {
        if (a.hi <= b.lo) return IntervalCmpOutcome::DefinitelyTrue;
        if (a.lo > b.hi) return IntervalCmpOutcome::DefinitelyFalse;
        return IntervalCmpOutcome::IndeterminateOverlap;
    }

    static IntervalCmpOutcome cmp_eq(const IntervalQ64_64& a, const IntervalQ64_64& b) noexcept {
        if (a.lo == a.hi && b.lo == b.hi && a.lo == b.lo) return IntervalCmpOutcome::DefinitelyTrue;
        if (a.hi < b.lo || b.hi < a.lo) return IntervalCmpOutcome::DefinitelyFalse;
        return IntervalCmpOutcome::IndeterminateOverlap;
    }

    static IntervalCmpOutcome cmp_ne(const IntervalQ64_64& a, const IntervalQ64_64& b) noexcept {
        if (a.hi < b.lo || b.hi < a.lo) return IntervalCmpOutcome::DefinitelyTrue;
        if (a.lo == a.hi && b.lo == b.hi && a.lo == b.lo) return IntervalCmpOutcome::DefinitelyFalse;
        return IntervalCmpOutcome::IndeterminateOverlap;
    }

    static IntervalQ64_64 hull_join(const IntervalQ64_64& a, const IntervalQ64_64& b) noexcept {
        if (a.status != IntervalStatus::Valid) return a;
        if (b.status != IntervalStatus::Valid) return b;
        return {std::min(a.lo, b.lo), std::max(a.hi, b.hi), IntervalStatus::Valid};
    }

    unsigned __int128 width_q64_u128() const noexcept {
        if (status != IntervalStatus::Valid || hi <= lo) return 0u;
        if (lo < 0 && hi >= 0) {
            return static_cast<unsigned __int128>(hi) +
                   static_cast<unsigned __int128>(-(lo + 1)) + 1u;
        }
        return static_cast<unsigned __int128>(hi - lo);
    }

    double width_real() const noexcept {
        if (status != IntervalStatus::Valid) return -1.0;
        unsigned __int128 span = width_q64_u128();
        return static_cast<double>(static_cast<long double>(span) / std::ldexp(1.0L, 64));
    }

    bool contains_exact_rat(const ExactRat& r) const {
        if (status != IntervalStatus::Valid) return false;
        // Exact check: lo * den <= r_sign * r.num * 2^64 <= hi * den
        ExactRat lo_r = ExactRat::from_i128(lo, kOneQ64);
        ExactRat hi_r = ExactRat::from_i128(hi, kOneQ64);
        return ExactRat::cmp(lo_r, r) <= 0 && ExactRat::cmp(r, hi_r) <= 0;
    }

    // Tightening via verified discrete circle invariant x^2 + y^2 = r0^2:
    // Given current y in [y.lo, y.hi], min(y^2) and max(y^2) yield sound bounds on x^2 = r0^2 - y^2.
    // Whenever 0 is not strictly inside [x.lo, x.hi] (or both signs handled carefully),
    // we take outward sqrt of [max(0, r0^2 - y^2_max), r0^2 - y^2_min] and intersect with x!
    static void tighten_circle_invariant(IntervalQ64_64& x, IntervalQ64_64& y, const ExactRat& r0_sq_rat) {
        if (x.status != IntervalStatus::Valid || y.status != IntervalStatus::Valid) return;
        // First apply verified coordinate box [-1, +1] when r0_sq == 1
        ExactRat one = ExactRat::from_i128(1, 1);
        if (r0_sq_rat == one) {
            x.lo = std::max(x.lo, -kOneQ64);
            x.hi = std::min(x.hi, kOneQ64);
            y.lo = std::max(y.lo, -kOneQ64);
            y.hi = std::min(y.hi, kOneQ64);
            if (x.lo > x.hi || y.lo > y.hi) {
                x.status = IntervalStatus::TrapDomain;
                return;
            }
        }
        auto apply_axis = [&](IntervalQ64_64& target, const IntervalQ64_64& other) {
            // Compute other^2 bounds exactly using WideInt256 (units Q128.128)
            WideInt256 oy_lo = WideInt256::mul_i128_exact(other.lo, other.lo);
            WideInt256 oy_hi = WideInt256::mul_i128_exact(other.hi, other.hi);
            WideInt256 o2_max = (WideInt256::cmp_mag(oy_lo, oy_hi) >= 0) ? oy_lo : oy_hi;
            WideInt256 o2_min{};
            if (other.lo > 0) o2_min = oy_lo;
            else if (other.hi < 0) o2_min = oy_hi;
            // r0^2 = 1.0 in Q128.128 => limbs[2] = 1
            if (r0_sq_rat != one) return;
            WideInt256 one_q128{};
            one_q128.limbs[2] = 1ULL;
            if (WideInt256::cmp_mag(one_q128, o2_min) < 0) return;
            WideInt256 rem_hi_sq = WideInt256::sub_mag(one_q128, o2_min);
            auto [sq_hi_fl, exact_hi] = WideInt256::isqrt_u256(rem_hi_sq);
            unsigned __int128 rad_hi = exact_hi ? sq_hi_fl : (sq_hi_fl + 1u);
            unsigned __int128 rad_lo = 0u;
            if (WideInt256::cmp_mag(one_q128, o2_max) >= 0) {
                WideInt256 rem_lo_sq = WideInt256::sub_mag(one_q128, o2_max);
                rad_lo = WideInt256::isqrt_u256(rem_lo_sq).first; // floor
            }
            if (rad_hi <= static_cast<unsigned __int128>(kI128Max)) {
                __int128 r_hi_s = static_cast<__int128>(rad_hi);
                __int128 r_lo_s = static_cast<__int128>(rad_lo);
                if (target.lo >= 0) {
                    target.lo = std::max(target.lo, r_lo_s);
                    target.hi = std::min(target.hi, r_hi_s);
                } else if (target.hi <= 0) {
                    target.lo = std::max(target.lo, -r_hi_s);
                    target.hi = std::min(target.hi, -r_lo_s);
                } else {
                    target.lo = std::max(target.lo, -r_hi_s);
                    target.hi = std::min(target.hi, r_hi_s);
                }
            }
        };
        apply_axis(x, y);
        apply_axis(y, x);
    }
};

} // namespace fn_shared

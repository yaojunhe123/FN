#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace fn_shared {

namespace detail {
inline constexpr std::array<uint32_t, 64> kSha256K{
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
    0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
    0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
    0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
    0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
    0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
    0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
    0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u
};

inline constexpr uint32_t rotr(uint32_t x, uint32_t n) noexcept {
    return (x >> n) | (x << (32u - n));
}
} // namespace detail

class Sha256 {
public:
    Sha256() noexcept { reset(); }

    void reset() noexcept {
        state_ = {
            0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
            0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u
        };
        bitlen_ = 0u;
        buflen_ = 0u;
    }

    void update(const uint8_t* data, size_t len) noexcept {
        for (size_t i = 0; i < len; ++i) {
            buf_[buflen_++] = data[i];
            if (buflen_ == 64u) {
                compress(buf_.data());
                bitlen_ += 512u;
                buflen_ = 0u;
            }
        }
    }

    void update(const std::string& s) noexcept {
        update(reinterpret_cast<const uint8_t*>(s.data()), s.size());
    }

    void update_u8(uint8_t v) noexcept { update(&v, 1u); }

    void update_u32(uint32_t v) noexcept {
        uint8_t b[4]{
            static_cast<uint8_t>(v & 0xFFu),
            static_cast<uint8_t>((v >> 8) & 0xFFu),
            static_cast<uint8_t>((v >> 16) & 0xFFu),
            static_cast<uint8_t>((v >> 24) & 0xFFu)
        };
        update(b, 4u);
    }

    void update_u64(uint64_t v) noexcept {
        uint8_t b[8]{};
        for (int i = 0; i < 8; ++i) b[i] = static_cast<uint8_t>((v >> (i * 8)) & 0xFFu);
        update(b, 8u);
    }

    void update_i64(int64_t v) noexcept { update_u64(static_cast<uint64_t>(v)); }

    void update_i128(__int128 v) noexcept {
        unsigned __int128 u = static_cast<unsigned __int128>(v);
        update_u64(static_cast<uint64_t>(u));
        update_u64(static_cast<uint64_t>(u >> 64));
    }

    std::array<uint8_t, 32> digest_bytes() const noexcept {
        std::array<uint32_t, 8> st = state_;
        std::array<uint8_t, 64> blk = buf_;
        size_t idx = buflen_;
        uint64_t tot_bits = bitlen_ + static_cast<uint64_t>(buflen_) * 8u;

        blk[idx++] = 0x80u;
        if (idx > 56u) {
            while (idx < 64u) blk[idx++] = 0u;
            compress_state(st, blk.data());
            idx = 0u;
        }
        while (idx < 56u) blk[idx++] = 0u;
        for (int i = 0; i < 8; ++i) {
            blk[56u + static_cast<size_t>(i)] = static_cast<uint8_t>((tot_bits >> ((7 - i) * 8)) & 0xFFu);
        }
        compress_state(st, blk.data());

        std::array<uint8_t, 32> out{};
        for (int i = 0; i < 8; ++i) {
            out[static_cast<size_t>(i * 4 + 0)] = static_cast<uint8_t>((st[static_cast<size_t>(i)] >> 24) & 0xFFu);
            out[static_cast<size_t>(i * 4 + 1)] = static_cast<uint8_t>((st[static_cast<size_t>(i)] >> 16) & 0xFFu);
            out[static_cast<size_t>(i * 4 + 2)] = static_cast<uint8_t>((st[static_cast<size_t>(i)] >> 8) & 0xFFu);
            out[static_cast<size_t>(i * 4 + 3)] = static_cast<uint8_t>(st[static_cast<size_t>(i)] & 0xFFu);
        }
        return out;
    }

    std::string digest_hex() const {
        static constexpr char kHex[] = "0123456789abcdef";
        auto dig = digest_bytes();
        std::string out(64u, '0');
        for (size_t i = 0; i < 32u; ++i) {
            out[i * 2u] = kHex[(dig[i] >> 4) & 0xFu];
            out[i * 2u + 1u] = kHex[dig[i] & 0xFu];
        }
        return out;
    }

private:
    std::array<uint32_t, 8> state_{};
    std::array<uint8_t, 64> buf_{};
    uint64_t bitlen_{0u};
    size_t buflen_{0u};

    void compress(const uint8_t* block) noexcept { compress_state(state_, block); }

    static void compress_state(std::array<uint32_t, 8>& st, const uint8_t* block) noexcept {
        uint32_t w[64]{};
        for (int i = 0; i < 16; ++i) {
            w[i] = (static_cast<uint32_t>(block[i * 4 + 0]) << 24) |
                   (static_cast<uint32_t>(block[i * 4 + 1]) << 16) |
                   (static_cast<uint32_t>(block[i * 4 + 2]) << 8) |
                   static_cast<uint32_t>(block[i * 4 + 3]);
        }
        for (int i = 16; i < 64; ++i) {
            uint32_t s0 = detail::rotr(w[i - 15], 7u) ^ detail::rotr(w[i - 15], 18u) ^ (w[i - 15] >> 3);
            uint32_t s1 = detail::rotr(w[i - 2], 17u) ^ detail::rotr(w[i - 2], 19u) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        uint32_t a = st[0], b = st[1], c = st[2], d = st[3];
        uint32_t e = st[4], f = st[5], g = st[6], h = st[7];
        for (int i = 0; i < 64; ++i) {
            uint32_t S1 = detail::rotr(e, 6u) ^ detail::rotr(e, 11u) ^ detail::rotr(e, 25u);
            uint32_t ch = (e & f) ^ ((~e) & g);
            uint32_t temp1 = h + S1 + ch + detail::kSha256K[static_cast<size_t>(i)] + w[i];
            uint32_t S0 = detail::rotr(a, 2u) ^ detail::rotr(a, 13u) ^ detail::rotr(a, 22u);
            uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
            uint32_t temp2 = S0 + maj;
            h = g; g = f; f = e; e = d + temp1;
            d = c; c = b; b = a; a = temp1 + temp2;
        }
        st[0] += a; st[1] += b; st[2] += c; st[3] += d;
        st[4] += e; st[5] += f; st[6] += g; st[7] += h;
    }
};

inline std::string sha256_bytes_hex(const std::vector<uint8_t>& bytes) {
    Sha256 s;
    if (!bytes.empty()) s.update(bytes.data(), bytes.size());
    return s.digest_hex();
}

inline std::array<uint8_t, 32> sha256_bytes_raw(const uint8_t* ptr, size_t n) {
    Sha256 s;
    if (n > 0) s.update(ptr, n);
    return s.digest_bytes();
}

inline std::string sha256_text_hex(const std::string& text) {
    Sha256 s;
    s.update(text);
    return s.digest_hex();
}

inline std::array<uint8_t, 32> hmac_sha256_bytes(
    const void* key, size_t key_len, const uint8_t* msg, size_t msg_len) noexcept {
    std::array<uint8_t, 64> k_block{};
    const auto* kp = static_cast<const uint8_t*>(key);
    if (kp && key_len > 64u) {
        Sha256 hk;
        hk.update(kp, key_len);
        auto kh = hk.digest_bytes();
        std::memcpy(k_block.data(), kh.data(), kh.size());
    } else if (kp && key_len > 0u) {
        std::memcpy(k_block.data(), kp, key_len);
    }
    std::array<uint8_t, 64> ipad{};
    std::array<uint8_t, 64> opad{};
    for (size_t i = 0u; i < 64u; ++i) {
        ipad[i] = static_cast<uint8_t>(k_block[i] ^ 0x36u);
        opad[i] = static_cast<uint8_t>(k_block[i] ^ 0x5Cu);
    }
    Sha256 inner;
    inner.update(ipad.data(), ipad.size());
    if (msg && msg_len > 0u) inner.update(msg, msg_len);
    auto inner_dig = inner.digest_bytes();

    Sha256 outer;
    outer.update(opad.data(), opad.size());
    outer.update(inner_dig.data(), inner_dig.size());
    return outer.digest_bytes();
}

inline std::string hmac_sha256_hex(const void* key, size_t key_len, const std::string& msg) {
    static constexpr char kHex[] = "0123456789abcdef";
    auto dig = hmac_sha256_bytes(
        key, key_len, reinterpret_cast<const uint8_t*>(msg.data()), msg.size());
    std::string out(64u, '0');
    for (size_t i = 0u; i < 32u; ++i) {
        out[i * 2u] = kHex[(dig[i] >> 4) & 0xFu];
        out[i * 2u + 1u] = kHex[dig[i] & 0xFu];
    }
    return out;
}

inline std::string hmac_sha256_hex(const std::string& key, const std::string& msg) {
    return hmac_sha256_hex(key.data(), key.size(), msg);
}

inline uint32_t fnv1a32_str(const std::string& s) noexcept {
    uint32_t h = 2166136261u;
    for (unsigned char c : s) {
        h ^= static_cast<uint32_t>(c);
        h *= 16777619u;
    }
    return h;
}

inline std::string sha256_file(const std::filesystem::path& p) {
    std::ifstream ifs(p, std::ios::binary);
    if (!ifs) throw std::runtime_error("Cannot open file for sha256: " + p.string());
    Sha256 s;
    std::array<uint8_t, 65536> buf{};
    while (ifs) {
        ifs.read(reinterpret_cast<char*>(buf.data()), static_cast<std::streamsize>(buf.size()));
        std::streamsize got = ifs.gcount();
        if (got > 0) s.update(buf.data(), static_cast<size_t>(got));
    }
    return s.digest_hex();
}

inline uint32_t crc32_compute(const uint8_t* data, size_t len) noexcept {
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; ++i) {
        crc ^= data[i];
        for (int b = 0; b < 8; ++b) {
            uint32_t mask = (crc & 1u) ? 0xEDB88320u : 0u;
            crc = (crc >> 1) ^ mask;
        }
    }
    return ~crc;
}

inline std::string bytes_to_hex(const std::vector<uint8_t>& b) {
    static constexpr char kHex[] = "0123456789abcdef";
    std::string out(b.size() * 2u, '0');
    for (size_t i = 0; i < b.size(); ++i) {
        out[i * 2u] = kHex[(b[i] >> 4) & 0xFu];
        out[i * 2u + 1u] = kHex[b[i] & 0xFu];
    }
    return out;
}

inline bool hex_to_bytes(const std::string& hex, std::vector<uint8_t>& out) {
    if ((hex.size() % 2u) != 0u) return false;
    out.resize(hex.size() / 2u);
    auto nib = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
        if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
        return -1;
    };
    for (size_t i = 0; i < out.size(); ++i) {
        int hi = nib(hex[i * 2u]);
        int lo = nib(hex[i * 2u + 1u]);
        if (hi < 0 || lo < 0) return false;
        out[i] = static_cast<uint8_t>((hi << 4) | lo);
    }
    return true;
}

inline std::string format_f64_scientific(double v) {
    if (!std::isfinite(v)) return "null";
    std::ostringstream oss;
    oss << std::scientific << std::setprecision(17) << v;
    return oss.str();
}

inline std::string escape_json(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8u);
    for (unsigned char c : s) {
        if (c == '\\') out += "\\\\";
        else if (c == '"') out += "\\\"";
        else if (c == '\n') out += "\\n";
        else if (c == '\r') out += "\\r";
        else if (c == '\t') out += "\\t";
        else if (c < 0x20u) {
            char buf[8];
            std::snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned>(c));
            out += buf;
        } else {
            out.push_back(static_cast<char>(c));
        }
    }
    return out;
}

inline std::string format_i128(__int128 v) {
    if (v == 0) return "0";
    bool neg = (v < 0);
    unsigned __int128 u = neg
        ? (static_cast<unsigned __int128>(-(v + 1)) + 1u)
        : static_cast<unsigned __int128>(v);
    std::string s;
    while (u > 0) {
        s.push_back(static_cast<char>('0' + static_cast<unsigned>(u % 10u)));
        u /= 10u;
    }
    if (neg) s.push_back('-');
    std::reverse(s.begin(), s.end());
    return s;
}

inline std::string read_text_file(const std::filesystem::path& p) {
    std::ifstream ifs(p, std::ios::binary);
    if (!ifs) throw std::runtime_error("Cannot open text file: " + p.string());
    std::ostringstream oss;
    oss << ifs.rdbuf();
    return oss.str();
}

inline void write_text_file(const std::filesystem::path& p, const std::string& content) {
    if (p.has_parent_path()) std::filesystem::create_directories(p.parent_path());
    std::ofstream ofs(p, std::ios::binary | std::ios::trunc);
    if (!ofs) throw std::runtime_error("Cannot write text file: " + p.string());
    ofs.write(content.data(), static_cast<std::streamsize>(content.size()));
    if (!ofs) throw std::runtime_error("Failed writing text file: " + p.string());
}

inline std::vector<uint8_t> read_binary_file(const std::filesystem::path& p) {
    std::ifstream ifs(p, std::ios::binary);
    if (!ifs) throw std::runtime_error("Cannot open binary file: " + p.string());
    ifs.seekg(0, std::ios::end);
    std::streamsize sz = ifs.tellg();
    ifs.seekg(0, std::ios::beg);
    std::vector<uint8_t> out(static_cast<size_t>(std::max<std::streamsize>(0, sz)));
    if (sz > 0) ifs.read(reinterpret_cast<char*>(out.data()), sz);
    return out;
}

inline void write_binary_file(const std::filesystem::path& p, const std::vector<uint8_t>& data) {
    if (p.has_parent_path()) std::filesystem::create_directories(p.parent_path());
    std::ofstream ofs(p, std::ios::binary | std::ios::trunc);
    if (!ofs) throw std::runtime_error("Cannot write binary file: " + p.string());
    if (!data.empty()) ofs.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    if (!ofs) throw std::runtime_error("Failed writing binary file: " + p.string());
}

} // namespace fn_shared

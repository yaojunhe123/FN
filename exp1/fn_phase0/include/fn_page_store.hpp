#pragma once

#include "sha256_util.hpp"

#include <array>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace fn_exp {

// Standard 4KB dual-superblock Copy-on-Write page store (clean-room neutral implementation).
inline constexpr uint32_t kFnPageBytes      = 4096u;
inline constexpr uint32_t kFnSuperMagic     = 0x464E5342u; // "FNSB"
inline constexpr uint32_t kFnDataMagic      = 0x464E5047u; // "FNPG"
inline constexpr uint32_t kFnMaxInlineSlots = 128u;

inline uint32_t crc32_ieee(const void* data, size_t len) noexcept {
    const auto* p = static_cast<const uint8_t*>(data);
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; ++i) {
        crc ^= p[i];
        for (int b = 0; b < 8; ++b) {
            crc = (crc & 1u) ? ((crc >> 1) ^ 0xEDB88320u) : (crc >> 1);
        }
    }
    return ~crc;
}

struct alignas(64) FnSuperblockPage {
    uint32_t magic{kFnSuperMagic};
    uint32_t slot_idx{0};
    uint64_t epoch{0};
    uint32_t status_root_page{2};
    uint32_t routing_root_page{3};
    uint32_t payload_page_count{0};
    uint32_t crc32{0};
    uint8_t  payload_sha256[32]{};
    uint8_t  reserved[kFnPageBytes - 64]{};
};
static_assert(sizeof(FnSuperblockPage) == kFnPageBytes);

struct alignas(64) FnIndexPage {
    uint32_t magic{kFnDataMagic};
    uint32_t page_kind{0}; // 1 = ActiveStatusIndex, 2 = TaskRoutingTable, 3 = WriteOncePayloadDirectory
    uint64_t epoch{0};
    uint32_t entry_count{0};
    uint32_t crc32{0};
    uint32_t entries[1018]{};
};
static_assert(sizeof(FnIndexPage) == kFnPageBytes);

struct FnPageReport {
    uint32_t page_id{0};
    std::string role;
    std::string mutability;
    uint32_t entry_count{0};
    uint32_t crc32{0};
};

inline uint32_t compute_sb_crc(FnSuperblockPage sb) noexcept {
    sb.crc32 = 0;
    return crc32_ieee(&sb, sizeof(sb));
}

inline uint32_t compute_idx_crc(FnIndexPage pg) noexcept {
    pg.crc32 = 0;
    return crc32_ieee(&pg, sizeof(pg));
}

class FnCowPageStore {
public:
    static std::vector<FnPageReport> write_image(
        const std::filesystem::path& path,
        uint64_t epoch,
        const std::vector<uint32_t>& status_entries,
        const std::vector<uint32_t>& route_entries,
        const std::vector<uint8_t>& kraft_bytes) {
        std::vector<uint8_t> img(16u * kFnPageBytes, 0u);

        auto write_page = [&](uint32_t pid, const void* ptr) {
            if (static_cast<size_t>(pid + 1u) * kFnPageBytes > img.size()) {
                img.resize(static_cast<size_t>(pid + 1u) * kFnPageBytes, 0u);
            }
            std::memcpy(img.data() + static_cast<size_t>(pid) * kFnPageBytes, ptr, kFnPageBytes);
        };

        // CoW pages 2 and 3 (or epoch-alternated even/odd slots)
        uint32_t status_pid = (epoch % 2 == 0) ? 2u : 4u;
        uint32_t route_pid  = (epoch % 2 == 0) ? 3u : 5u;

        FnIndexPage sp{};
        sp.page_kind = 1u;
        sp.epoch = epoch;
        sp.entry_count = static_cast<uint32_t>(std::min<size_t>(status_entries.size(), 1018u));
        for (size_t i = 0; i < sp.entry_count; ++i) sp.entries[i] = status_entries[i];
        sp.crc32 = compute_idx_crc(sp);
        write_page(status_pid, &sp);

        FnIndexPage rp{};
        rp.page_kind = 2u;
        rp.epoch = epoch;
        rp.entry_count = static_cast<uint32_t>(std::min<size_t>(route_entries.size(), 1018u));
        for (size_t i = 0; i < rp.entry_count; ++i) rp.entries[i] = route_entries[i];
        rp.crc32 = compute_idx_crc(rp);
        write_page(route_pid, &rp);

        // Write-once serialized genome pages starting at page 6
        uint32_t pcount = static_cast<uint32_t>((kraft_bytes.size() + kFnPageBytes - 1u) / kFnPageBytes);
        for (uint32_t p = 0; p < pcount; ++p) {
            std::array<uint8_t, kFnPageBytes> buf{};
            size_t off = static_cast<size_t>(p) * kFnPageBytes;
            size_t cnt = std::min<size_t>(kFnPageBytes, kraft_bytes.size() - off);
            std::memcpy(buf.data(), kraft_bytes.data() + off, cnt);
            write_page(6u + p, buf.data());
        }

        Sha256 ctx;
        ctx.update(kraft_bytes.data(), kraft_bytes.size());
        auto dig = ctx.digest_bytes();

        // Commit inactive alternating superblock slot
        uint32_t sb_slot = static_cast<uint32_t>(epoch % 2u);
        FnSuperblockPage sb{};
        sb.slot_idx = sb_slot;
        sb.epoch = epoch;
        sb.status_root_page = status_pid;
        sb.routing_root_page = route_pid;
        sb.payload_page_count = pcount;
        std::memcpy(sb.payload_sha256, dig.data(), 32u);
        sb.crc32 = compute_sb_crc(sb);
        write_page(sb_slot, &sb);

        std::ofstream ofs(path, std::ios::binary | std::ios::trunc);
        if (!ofs) throw std::runtime_error("Cannot open genome page file for writing: " + path.string());
        ofs.write(reinterpret_cast<const char*>(img.data()), static_cast<std::streamsize>(img.size()));
        if (!ofs) throw std::runtime_error("Failed writing genome page file: " + path.string());

        return {
            {sb_slot, "Superblock_ActiveSlot", "atomic_alternating_cow", 1u, sb.crc32},
            {status_pid, "ActiveStatusIndex_CoW", "versioned_cow_update", sp.entry_count, sp.crc32},
            {route_pid, "TaskRoutingTable_CoW", "atomic_versioned_cow", rp.entry_count, rp.crc32},
        };
    }

    static bool verify_cold_image(const std::filesystem::path& path, const std::vector<uint8_t>& expected_kraft_bytes) {
        std::ifstream ifs(path, std::ios::binary);
        if (!ifs) return false;
        ifs.seekg(0, std::ios::end);
        std::streamsize sz = ifs.tellg();
        if (sz < static_cast<std::streamsize>(6u * kFnPageBytes)) return false;
        ifs.seekg(0, std::ios::beg);
        std::vector<uint8_t> img(static_cast<size_t>(sz));
        ifs.read(reinterpret_cast<char*>(img.data()), sz);

        auto load_sb = [&](uint32_t slot, FnSuperblockPage& sb) -> bool {
            std::memcpy(&sb, img.data() + static_cast<size_t>(slot) * kFnPageBytes, sizeof(sb));
            if (sb.magic != kFnSuperMagic || sb.slot_idx != slot) return false;
            return compute_sb_crc(sb) == sb.crc32;
        };

        FnSuperblockPage a{}, b{}, chosen{};
        bool ok_a = load_sb(0u, a);
        bool ok_b = load_sb(1u, b);
        if (!ok_a && !ok_b) return false;
        chosen = (ok_a && (!ok_b || a.epoch >= b.epoch)) ? a : b;

        auto check_idx = [&](uint32_t pid, uint32_t expect_kind) -> bool {
            if (static_cast<size_t>(pid + 1u) * kFnPageBytes > img.size()) return false;
            FnIndexPage pg{};
            std::memcpy(&pg, img.data() + static_cast<size_t>(pid) * kFnPageBytes, sizeof(pg));
            return pg.magic == kFnDataMagic && pg.page_kind == expect_kind && compute_idx_crc(pg) == pg.crc32;
        };
        if (!check_idx(chosen.status_root_page, 1u) || !check_idx(chosen.routing_root_page, 2u)) return false;

        Sha256 ctx;
        ctx.update(expected_kraft_bytes.data(), expected_kraft_bytes.size());
        auto dig = ctx.digest_bytes();
        return std::memcmp(dig.data(), chosen.payload_sha256, 32u) == 0;
    }
};

} // namespace fn_exp

#pragma once

#include "complete_kraft_codec.hpp"

#include <array>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace fn_shared {

inline constexpr uint64_t kFnPageBytes = 4096u;
inline constexpr uint32_t kFnSuperMagic = 0x464E5342u; // "FNSB"
inline constexpr uint32_t kFnIndexMagic = 0x464E4958u; // "FNIX"
inline constexpr uint32_t kFnOrganL2Magic = 0x464E4C32u; // "FNL2"

struct FnSuperblockPage {
    uint32_t magic{kFnSuperMagic};
    uint32_t version{2};
    uint32_t slot_idx{0};
    uint32_t epoch{0};
    uint32_t status_root_page{0};
    uint32_t routing_root_page{0};
    uint32_t organ_dir_root_page{0};
    uint32_t payload_start_page{0};
    uint32_t payload_page_count{0};
    uint32_t payload_byte_len{0};
    uint32_t total_pages_allocated{0};
    uint32_t reserved{0};
    uint8_t  payload_sha256[32]{};
    uint32_t crc32{0};
};

struct CowIndexEntry {
    uint32_t key_id{0};
    uint32_t value_i32{0};
    uint32_t flags{0};
    uint32_t epoch{0};
};

struct FnIndexPage {
    uint32_t magic{kFnIndexMagic};
    uint32_t page_kind{0}; // 1=Status, 2=Routing
    uint32_t epoch{0};
    uint32_t entry_count{0};
    CowIndexEntry entries[250]{};
    uint32_t crc32{0};
};

struct OrganDirEntry {
    uint32_t organ_id{0};
    uint32_t birth_epoch{0};
    uint32_t l2_start_page{0};
    uint32_t l2_page_count{0};
    uint32_t l2_byte_len{0};
    uint32_t reserved{0};
    uint8_t  l2_sha256[32]{};
};

struct FnOrganDirPage {
    uint32_t magic{kFnOrganL2Magic};
    uint32_t epoch{0};
    uint32_t organ_count{0};
    uint32_t crc32{0};
    OrganDirEntry entries[64]{};
};

inline uint32_t compute_sb_crc(FnSuperblockPage sb) noexcept {
    sb.crc32 = 0u;
    return crc32_compute(reinterpret_cast<const uint8_t*>(&sb), sizeof(sb));
}

inline uint32_t compute_idx_crc(FnIndexPage pg) noexcept {
    pg.crc32 = 0u;
    return crc32_compute(reinterpret_cast<const uint8_t*>(&pg), sizeof(pg));
}

inline uint32_t compute_dir_crc(FnOrganDirPage dg) noexcept {
    dg.crc32 = 0u;
    return crc32_compute(reinterpret_cast<const uint8_t*>(&dg), sizeof(dg));
}

struct ColdImageInspectResult {
    bool valid{false};
    bool used_fallback_superblock{false};
    uint32_t active_slot{0};
    uint32_t active_epoch{0};
    uint32_t total_pages{0};
    uint32_t status_root_page{0};
    uint32_t routing_root_page{0};
    uint32_t organ_dir_root_page{0};
    uint32_t payload_start_page{0};
    uint32_t payload_page_count{0};
    std::string on_disk_payload_sha256{};
    std::vector<uint8_t> extracted_kraft_bytes{};
    std::vector<OrganDirEntry> organ_dir{};
    std::string error_reason{};
};

struct PageSummary {
    uint32_t page_id{0};
    std::string role{};
    std::string mutability{};
    uint32_t entries{0};
    uint32_t crc32{0};
};

class FnCowPageStore {
public:
    static std::vector<uint8_t> serialize_organ_l2_bytes(const OrganPayload& o) {
        BitWriter bw;
        encode_ast(bw, o.ast);
        bw.push_string(o.ast_sha256);
        return pack_kraft_bits(bw.bits);
    }

    static std::vector<PageSummary> commit_cow_epoch(
        const std::filesystem::path& path,
        const std::filesystem::path* prev_path_opt,
        const SystemState& state,
        std::vector<uint8_t>& out_kraft_bytes) {
        std::vector<uint8_t> img;
        std::vector<OrganDirEntry> existing_dir;
        uint32_t alloc_cursor = 2u; // Pages 0 & 1 reserved strictly for Superblock slots!
        uint32_t next_sb_slot = 0u;

        const std::filesystem::path* seed_src = nullptr;
        if (prev_path_opt != nullptr && std::filesystem::exists(*prev_path_opt)) {
            seed_src = prev_path_opt;
        } else if (std::filesystem::exists(path)) {
            seed_src = &path;
        }

        if (seed_src != nullptr) {
            ColdImageInspectResult prev = verify_and_extract_cold_image(*seed_src);
            if (!prev.valid) {
                throw std::runtime_error("Previous CoW genome image invalid: " + prev.error_reason);
            }
            img = read_binary_file(*seed_src);
            existing_dir = prev.organ_dir;
            alloc_cursor = prev.total_pages;
            next_sb_slot = 1u - (prev.active_slot & 1u);
            if (img.size() < static_cast<size_t>(alloc_cursor) * kFnPageBytes) {
                img.resize(static_cast<size_t>(alloc_cursor) * kFnPageBytes, 0u);
            }
        } else {
            img.assign(2u * kFnPageBytes, 0u);
        }

        auto ensure_pages = [&](uint32_t end_page) {
            size_t need = static_cast<size_t>(end_page) * kFnPageBytes;
            if (img.size() < need) img.resize(need, 0u);
        };
        auto write_page = [&](uint32_t pid, const void* src, size_t bytes) {
            ensure_pages(pid + 1u);
            std::memset(img.data() + static_cast<size_t>(pid) * kFnPageBytes, 0, kFnPageBytes);
            std::memcpy(img.data() + static_cast<size_t>(pid) * kFnPageBytes, src, std::min<size_t>(bytes, kFnPageBytes));
        };

        // 1. Preserve immutable L2 pages for already committed organs; append ONLY new organs at alloc_cursor!
        std::vector<OrganDirEntry> next_dir = existing_dir;
        for (const auto& o : state.organs) {
            bool found = false;
            for (const auto& de : next_dir) {
                if (de.organ_id == o.id) {
                    (void)o;
                    found = true;
                    break;
                }
            }
            if (!found) {
                std::vector<uint8_t> l2_bytes = serialize_organ_l2_bytes(o);
                uint32_t pcnt = static_cast<uint32_t>((l2_bytes.size() + kFnPageBytes - 1u) / kFnPageBytes);
                if (pcnt == 0u) pcnt = 1u;
                uint32_t start_pid = alloc_cursor;
                alloc_cursor += pcnt;
                ensure_pages(alloc_cursor);
                for (uint32_t p = 0; p < pcnt; ++p) {
                    size_t off = static_cast<size_t>(p) * kFnPageBytes;
                    size_t cnt = (off < l2_bytes.size()) ? std::min<size_t>(kFnPageBytes, l2_bytes.size() - off) : 0u;
                    write_page(start_pid + p, l2_bytes.data() + off, cnt);
                }
                auto dig = sha256_bytes_raw(l2_bytes.data(), l2_bytes.size());
                OrganDirEntry de{};
                de.organ_id = o.id;
                de.birth_epoch = o.birth_epoch;
                de.l2_start_page = start_pid;
                de.l2_page_count = pcnt;
                de.l2_byte_len = static_cast<uint32_t>(l2_bytes.size());
                std::memcpy(de.l2_sha256, dig.data(), 32u);
                next_dir.push_back(de);

                (void)o;
            }
        }

        // Encode AFTER L2 immutable page assignments so genome.kraft.bin == extracted on-disk .fngenome payload!
        BitWriter sbw;
        encode_system_state(sbw, state);
        out_kraft_bytes = pack_kraft_bits(sbw.bits);
        uint32_t payload_start = alloc_cursor;
        uint32_t pcount = static_cast<uint32_t>((out_kraft_bytes.size() + kFnPageBytes - 1u) / kFnPageBytes);
        if (pcount == 0u) pcount = 1u;
        alloc_cursor += pcount;
        ensure_pages(alloc_cursor);
        for (uint32_t p = 0u; p < pcount; ++p) {
            size_t off = static_cast<size_t>(p) * kFnPageBytes;
            size_t cnt = (off < out_kraft_bytes.size()) ? std::min<size_t>(kFnPageBytes, out_kraft_bytes.size() - off) : 0u;
            write_page(payload_start + p, out_kraft_bytes.data() + off, cnt);
        }

        // 2. Append new CoW index pages (Status, Routing, OrganDirectory) never overwriting previous epoch index pages!
        uint32_t status_pid = alloc_cursor++;
        uint32_t route_pid = alloc_cursor++;
        uint32_t dir_pid = alloc_cursor++;
        ensure_pages(alloc_cursor);

        FnIndexPage sp{};
        sp.page_kind = 1u;
        sp.epoch = state.epoch;
        sp.entry_count = static_cast<uint32_t>(std::min<size_t>(state.status_index.size(), 250u));
        for (size_t i = 0; i < sp.entry_count; ++i) {
            sp.entries[i] = {
                state.status_index[i].organ_id,
                static_cast<uint32_t>(state.status_index[i].mut_stage),
                static_cast<uint32_t>(state.status_index[i].active_flag),
                state.status_index[i].updated_epoch
            };
        }
        sp.crc32 = compute_idx_crc(sp);
        write_page(status_pid, &sp, sizeof(sp));

        FnIndexPage rp{};
        rp.page_kind = 2u;
        rp.epoch = state.epoch;
        rp.entry_count = static_cast<uint32_t>(std::min<size_t>(state.routing_table.size(), 250u));
        for (size_t i = 0; i < rp.entry_count; ++i) {
            rp.entries[i] = {
                state.routing_table[i].task_id,
                static_cast<uint32_t>(state.routing_table[i].organ_id),
                0u,
                state.routing_table[i].updated_epoch
            };
        }
        rp.crc32 = compute_idx_crc(rp);
        write_page(route_pid, &rp, sizeof(rp));

        FnOrganDirPage dp{};
        dp.epoch = state.epoch;
        dp.organ_count = static_cast<uint32_t>(std::min<size_t>(next_dir.size(), 64u));
        for (size_t i = 0; i < dp.organ_count; ++i) dp.entries[i] = next_dir[i];
        dp.crc32 = compute_dir_crc(dp);
        write_page(dir_pid, &dp, sizeof(dp));

        // 3. Commit ONLY the alternating Superblock slot = state.epoch % 2
        auto dig = sha256_bytes_raw(out_kraft_bytes.data(), out_kraft_bytes.size());
        uint32_t sb_slot = next_sb_slot;
        FnSuperblockPage sb{};
        sb.slot_idx = sb_slot;
        sb.epoch = state.epoch;
        sb.status_root_page = status_pid;
        sb.routing_root_page = route_pid;
        sb.organ_dir_root_page = dir_pid;
        sb.payload_start_page = payload_start;
        sb.payload_page_count = pcount;
        sb.payload_byte_len = static_cast<uint32_t>(out_kraft_bytes.size());
        sb.total_pages_allocated = alloc_cursor;
        std::memcpy(sb.payload_sha256, dig.data(), 32u);
        sb.crc32 = compute_sb_crc(sb);
        write_page(sb_slot, &sb, sizeof(sb));

        write_binary_file(path, img);

        std::vector<PageSummary> summaries;
        summaries.push_back({sb_slot, "Superblock_ActiveSlot", "atomic_alternating_cow", 1u, sb.crc32});
        summaries.push_back({status_pid, "ActiveStatusIndex_CoW", "versioned_cow_append", sp.entry_count, sp.crc32});
        summaries.push_back({route_pid, "TaskRoutingTable_CoW", "atomic_versioned_cow_append", rp.entry_count, rp.crc32});
        summaries.push_back({dir_pid, "OrganL2Directory_CoW", "append_only_l2_index", dp.organ_count, dp.crc32});
        for (const auto& de : next_dir) {
            summaries.push_back({de.l2_start_page, "Organ_" + std::to_string(de.organ_id) + "_L2Payload", "write_once_immutable", de.l2_page_count, 0u});
        }
        return summaries;
    }

    static ColdImageInspectResult verify_and_extract_cold_image(const std::filesystem::path& path) {
        ColdImageInspectResult res;
        if (!std::filesystem::exists(path)) {
            res.error_reason = "File does not exist";
            return res;
        }
        std::vector<uint8_t> img = read_binary_file(path);
        if (img.size() < 2u * kFnPageBytes || (img.size() % kFnPageBytes) != 0u) {
            res.error_reason = "Invalid image size";
            return res;
        }
        uint32_t file_pages = static_cast<uint32_t>(img.size() / kFnPageBytes);

        auto load_sb = [&](uint32_t slot, FnSuperblockPage& sb) -> bool {
            std::memcpy(&sb, img.data() + static_cast<size_t>(slot) * kFnPageBytes, sizeof(sb));
            if (sb.magic != kFnSuperMagic || sb.slot_idx != slot || sb.version != 2u) return false;
            return compute_sb_crc(sb) == sb.crc32;
        };

        FnSuperblockPage a{}, b{}, chosen{};
        bool ok_a = load_sb(0u, a);
        bool ok_b = load_sb(1u, b);
        if (!ok_a && !ok_b) {
            res.error_reason = "Both Superblock slots failed CRC/magic verification";
            return res;
        }
        if (ok_a && ok_b) {
            chosen = (a.epoch >= b.epoch) ? a : b;
        } else {
            chosen = ok_a ? a : b;
            // If only one slot is valid and epoch > 0, crash recovery fell back to surviving superblock
            if (chosen.epoch > 0u) res.used_fallback_superblock = true;
            // Detect torn newer slot: check if the other slot looks non-zero / higher-epoch torn
            uint32_t other_slot = ok_a ? 1u : 0u;
            bool other_nonzero = false;
            for (size_t i = 0; i < sizeof(FnSuperblockPage); ++i) {
                if (img[static_cast<size_t>(other_slot) * kFnPageBytes + i] != 0u) {
                    other_nonzero = true;
                    break;
                }
            }
            if (other_nonzero) res.used_fallback_superblock = true;
        }

        if (chosen.status_root_page >= file_pages ||
            chosen.routing_root_page >= file_pages ||
            chosen.organ_dir_root_page >= file_pages ||
            chosen.payload_start_page + chosen.payload_page_count > file_pages ||
            chosen.payload_byte_len > chosen.payload_page_count * kFnPageBytes) {
            res.error_reason = "Superblock page pointers out of image bounds";
            return res;
        }

        auto check_idx = [&](uint32_t pid, uint32_t expect_kind) -> bool {
            FnIndexPage pg{};
            std::memcpy(&pg, img.data() + static_cast<size_t>(pid) * kFnPageBytes, sizeof(pg));
            return pg.magic == kFnIndexMagic && pg.page_kind == expect_kind && compute_idx_crc(pg) == pg.crc32;
        };
        if (!check_idx(chosen.status_root_page, 1u) || !check_idx(chosen.routing_root_page, 2u)) {
            res.error_reason = "Status or Routing CoW index page CRC mismatch";
            return res;
        }

        FnOrganDirPage dp{};
        std::memcpy(&dp, img.data() + static_cast<size_t>(chosen.organ_dir_root_page) * kFnPageBytes, sizeof(dp));
        if (dp.magic != kFnOrganL2Magic || compute_dir_crc(dp) != dp.crc32 || dp.organ_count > 64u) {
            res.error_reason = "Organ L2 directory page CRC mismatch";
            return res;
        }

        // Hash ACTUAL on-disk payload pages (NEVER trusting an external caller buffer!)
        std::vector<uint8_t> on_disk_payload(chosen.payload_byte_len, 0u);
        if (chosen.payload_byte_len > 0u) {
            std::memcpy(
                on_disk_payload.data(),
                img.data() + static_cast<size_t>(chosen.payload_start_page) * kFnPageBytes,
                chosen.payload_byte_len);
        }
        auto actual_dig = sha256_bytes_raw(on_disk_payload.data(), on_disk_payload.size());
        if (std::memcmp(actual_dig.data(), chosen.payload_sha256, 32u) != 0) {
            res.error_reason = "On-disk .fngenome payload page SHA-256 mismatch against superblock";
            return res;
        }

        // Verify EVERY L2 organ payload page checksum on disk
        for (uint32_t i = 0; i < dp.organ_count; ++i) {
            const OrganDirEntry& de = dp.entries[i];
            if (de.l2_start_page + de.l2_page_count > file_pages ||
                de.l2_byte_len > de.l2_page_count * kFnPageBytes) {
                res.error_reason = "Organ L2 page pointer out of image bounds";
                return res;
            }
            const uint8_t* l2_ptr = img.data() + static_cast<size_t>(de.l2_start_page) * kFnPageBytes;
            auto l2_dig = sha256_bytes_raw(l2_ptr, de.l2_byte_len);
            if (std::memcmp(l2_dig.data(), de.l2_sha256, 32u) != 0) {
                res.error_reason = "On-disk Organ L2 immutable page SHA-256 corrupted for organ " + std::to_string(de.organ_id);
                return res;
            }
            res.organ_dir.push_back(de);
        }

        res.valid = true;
        res.active_slot = chosen.slot_idx;
        res.active_epoch = chosen.epoch;
        res.total_pages = file_pages;
        res.status_root_page = chosen.status_root_page;
        res.routing_root_page = chosen.routing_root_page;
        res.organ_dir_root_page = chosen.organ_dir_root_page;
        res.payload_start_page = chosen.payload_start_page;
        res.payload_page_count = chosen.payload_page_count;
        res.on_disk_payload_sha256 = sha256_bytes_hex(on_disk_payload);
        res.extracted_kraft_bytes = std::move(on_disk_payload);
        return res;
    }
};

} // namespace fn_shared

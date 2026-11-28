#pragma once

#include "kraft_codec.hpp"
#include "sha256_util.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstdint>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace fn_exp {

// True persistent append-only 4KB dual-superblock Copy-on-Write page store.
// Uses POSIX open/pread/pwrite/fsync with ZERO O_TRUNC on commits.
inline constexpr uint32_t kFnPageBytes      = 4096u;
inline constexpr uint32_t kFnSuperMagic     = 0x464E5342u; // "FNSB"
inline constexpr uint32_t kFnDirMagic       = 0x464E4452u; // "FNDR"
inline constexpr uint32_t kFnBlobMagic      = 0x464E424Cu; // "FNBL"
inline constexpr uint32_t kDirPayloadWords  = 1015u;
inline constexpr uint32_t kBlobPayloadBytes = 4072u;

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
    uint64_t tx_seq{0};
    uint64_t epoch{0};
    uint32_t total_allocated_pages{2};
    uint32_t organ_dir_root_page{0};
    uint32_t status_root_page{0};
    uint32_t routing_root_page{0};
    uint32_t state_root_page{0};
    uint32_t state_page_count{0};
    uint64_t state_byte_len{0};
    uint32_t crc32{0};
    uint32_t reserved_pad{0};
    uint8_t  state_sha256[32]{};
    uint8_t  reserved[kFnPageBytes - 96]{};
};
static_assert(sizeof(FnSuperblockPage) == kFnPageBytes);

struct alignas(64) FnDirPage {
    uint32_t magic{kFnDirMagic};
    uint32_t page_kind{0}; // 1=ActiveStatus, 2=TaskRouting, 3=OrganPayloadPtrDir
    uint32_t epoch{0};
    uint32_t next_page{0}; // 0 = end of chain
    uint32_t entry_count{0};
    uint32_t word_count{0};
    uint32_t words_per_entry{1};
    uint32_t crc32{0};
    uint32_t words[kDirPayloadWords]{};
    uint32_t pad[1]{};
};
static_assert(sizeof(FnDirPage) == kFnPageBytes);

struct alignas(64) FnBlobPage {
    uint32_t magic{kFnBlobMagic};
    uint32_t blob_kind{0}; // 1=WriteOnceOrganPayload, 2=FullKraftState
    uint32_t owner_id{0};
    uint32_t chunk_idx{0};
    uint32_t chunk_bytes{0};
    uint32_t crc32{0};
    uint8_t  data[kBlobPayloadBytes]{};
};
static_assert(sizeof(FnBlobPage) == kFnPageBytes);

struct FnPageReport {
    uint32_t    page_id{0};
    std::string role;
    std::string mutability;
    uint32_t    entry_count{0};
    uint32_t    crc32{0};
};

struct OrganPageExtent {
    uint32_t organ_id{0};
    uint32_t first_page{0};
    uint32_t page_count{0};
    uint32_t byte_len{0};
    std::array<uint8_t, 32> payload_sha256{};
};

inline uint32_t compute_sb_crc(const FnSuperblockPage& in) noexcept {
    FnSuperblockPage sb = in;
    sb.crc32 = 0;
    return crc32_ieee(&sb, sizeof(sb));
}

inline uint32_t compute_dir_crc(const FnDirPage& in) noexcept {
    FnDirPage pg = in;
    pg.crc32 = 0;
    return crc32_ieee(&pg, sizeof(pg));
}

inline uint32_t compute_blob_crc(const FnBlobPage& in) noexcept {
    FnBlobPage pg = in;
    pg.crc32 = 0;
    return crc32_ieee(&pg, sizeof(pg));
}

inline bool pread_exact(int fd, void* dst, size_t bytes, uint64_t offset) noexcept {
    auto* p = static_cast<uint8_t*>(dst);
    size_t done = 0;
    while (done < bytes) {
        ssize_t n = ::pread(fd, p + done, bytes - done, static_cast<off_t>(offset + done));
        if (n < 0) {
            if (errno == EINTR) continue;
            return false;
        }
        if (n == 0) return false;
        done += static_cast<size_t>(n);
    }
    return true;
}

inline void fsync_checked(int fd, bool simulate_fail = false) {
    if (simulate_fail) {
        throw std::runtime_error("Simulated fsync persistence barrier failure");
    }
    while (::fsync(fd) != 0) {
        if (errno == EINTR) continue;
        throw std::runtime_error("fsync failed on CoW page store");
    }
}

inline void pwrite_exact(int fd, const void* src, size_t bytes, uint64_t offset) {
    const auto* p = static_cast<const uint8_t*>(src);
    size_t done = 0;
    while (done < bytes) {
        ssize_t n = ::pwrite(fd, p + done, bytes - done, static_cast<off_t>(offset + done));
        if (n < 0) {
            if (errno == EINTR) continue;
            throw std::runtime_error("pwrite failed on page store");
        }
        done += static_cast<size_t>(n);
    }
}

class FnCowPageStore {
public:
    static std::vector<uint8_t> pack_bits(const std::vector<uint8_t>& bits) {
        std::vector<uint8_t> out(8 + (bits.size() + 7) / 8, 0u);
        uint64_t blen = static_cast<uint64_t>(bits.size());
        for (int i = 0; i < 8; ++i) out[i] = static_cast<uint8_t>((blen >> (i * 8)) & 0xFFu);
        for (size_t i = 0; i < bits.size(); ++i) {
            if (bits[i]) out[8 + i / 8] |= static_cast<uint8_t>(1u << (i % 8));
        }
        return out;
    }

    static std::vector<uint8_t> unpack_bits(const std::vector<uint8_t>& packed) {
        if (packed.size() < 8) throw std::runtime_error("Truncated packed kraft header");
        uint64_t blen = 0;
        for (int i = 0; i < 8; ++i) blen |= (static_cast<uint64_t>(packed[static_cast<size_t>(i)]) << (i * 8));
        if (packed.size() < 8 + (blen + 7) / 8) throw std::runtime_error("Truncated packed kraft body");
        std::vector<uint8_t> bits(static_cast<size_t>(blen), 0u);
        for (uint64_t i = 0; i < blen; ++i) {
            bits[static_cast<size_t>(i)] = (packed[8 + static_cast<size_t>(i / 8)] >> (i % 8)) & 1u;
        }
        return bits;
    }

    static std::vector<FnPageReport> init_empty_store(const std::filesystem::path& path) {
        if (path.has_parent_path()) std::filesystem::create_directories(path.parent_path());
        int fd = ::open(path.c_str(), O_RDWR | O_CREAT | O_TRUNC, 0644);
        if (fd < 0) throw std::runtime_error("Cannot create CoW image: " + path.string());
        try {
            std::array<uint8_t, kFnPageBytes> blank{};
            pwrite_exact(fd, blank.data(), kFnPageBytes, kFnPageBytes);

            FnSuperblockPage sb{};
            sb.slot_idx = 0;
            sb.tx_seq = 0;
            sb.epoch = 0;
            sb.total_allocated_pages = 2;
            sb.crc32 = compute_sb_crc(sb);
            pwrite_exact(fd, &sb, kFnPageBytes, 0);
            fsync_checked(fd);
            ::close(fd);
            return {{0u, "Superblock_InitSlot0", "atomic_alternating_cow", 0u, sb.crc32}};
        } catch (...) {
            ::close(fd);
            throw;
        }
    }

    static bool select_latest_superblock(int fd, uint64_t file_bytes, FnSuperblockPage& chosen_out) noexcept {
        auto try_slot = [&](uint32_t slot, FnSuperblockPage& sb) -> bool {
            if (file_bytes < static_cast<uint64_t>(slot + 1u) * kFnPageBytes) return false;
            if (!pread_exact(fd, &sb, sizeof(sb), static_cast<uint64_t>(slot) * kFnPageBytes)) return false;
            if (sb.magic != kFnSuperMagic || sb.slot_idx != slot) return false;
            if (compute_sb_crc(sb) != sb.crc32) return false;
            if (sb.total_allocated_pages < 2u) return false;
            if (file_bytes < static_cast<uint64_t>(sb.total_allocated_pages) * kFnPageBytes) return false;
            return true;
        };
        FnSuperblockPage a{}, b{};
        bool ok_a = try_slot(0u, a);
        bool ok_b = try_slot(1u, b);
        if (!ok_a && !ok_b) return false;
        if (ok_a && (!ok_b || a.tx_seq >= b.tx_seq)) chosen_out = a;
        else chosen_out = b;
        return true;
    }

    static bool read_dir_chain(
        int fd, uint32_t root_page, uint32_t expect_kind,
        uint32_t max_page_limit, std::vector<uint32_t>& words_out, uint32_t& words_per_entry_out) noexcept {
        words_out.clear();
        if (root_page == 0) return true;
        uint32_t cur = root_page;
        uint32_t hops = 0;
        while (cur != 0) {
            if (cur < 2u || cur >= max_page_limit || ++hops > max_page_limit) return false;
            FnDirPage pg{};
            if (!pread_exact(fd, &pg, sizeof(pg), static_cast<uint64_t>(cur) * kFnPageBytes)) return false;
            if (pg.magic != kFnDirMagic || pg.page_kind != expect_kind) return false;
            if (pg.word_count > kDirPayloadWords || compute_dir_crc(pg) != pg.crc32) return false;
            if (hops == 1u) words_per_entry_out = pg.words_per_entry;
            else if (pg.words_per_entry != words_per_entry_out) return false;
            for (uint32_t i = 0; i < pg.word_count; ++i) words_out.push_back(pg.words[i]);
            cur = pg.next_page;
        }
        return true;
    }

    static std::vector<uint32_t> write_dir_chain(
        int fd, uint32_t& append_cursor, uint32_t page_kind, uint32_t epoch,
        uint32_t words_per_entry, const std::vector<uint32_t>& all_words,
        std::vector<FnPageReport>& reports) {
        if (all_words.empty()) return {0u};
        const uint32_t max_entries_per_pg = kDirPayloadWords / words_per_entry;
        const uint32_t chunk_words_cap = max_entries_per_pg * words_per_entry;
        uint32_t num_pages = static_cast<uint32_t>((all_words.size() + chunk_words_cap - 1u) / chunk_words_cap);
        uint32_t first_pid = append_cursor;
        std::vector<uint32_t> pids;
        pids.reserve(num_pages);
        for (uint32_t p = 0; p < num_pages; ++p) {
            uint32_t pid = append_cursor++;
            pids.push_back(pid);
            FnDirPage pg{};
            pg.page_kind = page_kind;
            pg.epoch = epoch;
            pg.next_page = (p + 1u < num_pages) ? (pid + 1u) : 0u;
            size_t off = static_cast<size_t>(p) * chunk_words_cap;
            size_t cnt = std::min<size_t>(chunk_words_cap, all_words.size() - off);
            pg.word_count = static_cast<uint32_t>(cnt);
            pg.words_per_entry = words_per_entry;
            pg.entry_count = static_cast<uint32_t>(cnt / words_per_entry);
            for (size_t i = 0; i < cnt; ++i) pg.words[i] = all_words[off + i];
            pg.crc32 = compute_dir_crc(pg);
            pwrite_exact(fd, &pg, sizeof(pg), static_cast<uint64_t>(pid) * kFnPageBytes);

            std::string role = (page_kind == 1u) ? "ActiveStatusIndex_CoW"
                             : (page_kind == 2u) ? "TaskRoutingTable_CoW"
                                                 : "WriteOnceOrganDir_CoW";
            std::string mut = (page_kind == 3u) ? "append_only_organ_dir" : "versioned_cow_update";
            reports.push_back({pid, role, mut, pg.entry_count, pg.crc32});
        }
        (void)first_pid;
        return pids;
    }

    static std::vector<OrganPageExtent> decode_organ_extents(
        const std::vector<uint32_t>& words, uint32_t words_per_entry) {
        std::vector<OrganPageExtent> out;
        if (words.empty()) return out;
        if (words_per_entry != 12u || words.size() % 12u != 0u) {
            throw std::runtime_error("Corrupted organ extent directory");
        }
        for (size_t i = 0; i < words.size(); i += 12u) {
            OrganPageExtent ex;
            ex.organ_id = words[i + 0];
            ex.first_page = words[i + 1];
            ex.page_count = words[i + 2];
            ex.byte_len = words[i + 3];
            for (size_t k = 0; k < 8u; ++k) {
                uint32_t w = words[i + 4u + k];
                ex.payload_sha256[k * 4 + 0] = static_cast<uint8_t>((w >> 24) & 0xFFu);
                ex.payload_sha256[k * 4 + 1] = static_cast<uint8_t>((w >> 16) & 0xFFu);
                ex.payload_sha256[k * 4 + 2] = static_cast<uint8_t>((w >> 8) & 0xFFu);
                ex.payload_sha256[k * 4 + 3] = static_cast<uint8_t>(w & 0xFFu);
            }
            out.push_back(ex);
        }
        return out;
    }

    static std::vector<uint32_t> encode_organ_extents(const std::vector<OrganPageExtent>& exs) {
        std::vector<uint32_t> w;
        w.reserve(exs.size() * 12u);
        for (const auto& ex : exs) {
            w.push_back(ex.organ_id);
            w.push_back(ex.first_page);
            w.push_back(ex.page_count);
            w.push_back(ex.byte_len);
            for (size_t k = 0; k < 8u; ++k) {
                uint32_t wd = (static_cast<uint32_t>(ex.payload_sha256[k * 4 + 0]) << 24) |
                              (static_cast<uint32_t>(ex.payload_sha256[k * 4 + 1]) << 16) |
                              (static_cast<uint32_t>(ex.payload_sha256[k * 4 + 2]) << 8) |
                              static_cast<uint32_t>(ex.payload_sha256[k * 4 + 3]);
                w.push_back(wd);
            }
        }
        return w;
    }

    static bool verify_blob_chain(
        int fd, uint32_t first_page, uint32_t page_count, uint64_t expected_byte_len,
        uint32_t expect_kind, uint32_t expect_owner, uint32_t max_page_limit,
        std::vector<uint8_t>& bytes_out) noexcept {
        bytes_out.clear();
        if (page_count == 0) return expected_byte_len == 0;
        if (first_page < 2u || static_cast<uint64_t>(first_page) + page_count > max_page_limit) return false;
        bytes_out.reserve(static_cast<size_t>(expected_byte_len));
        for (uint32_t i = 0; i < page_count; ++i) {
            FnBlobPage pg{};
            if (!pread_exact(fd, &pg, sizeof(pg), static_cast<uint64_t>(first_page + i) * kFnPageBytes)) return false;
            if (pg.magic != kFnBlobMagic || pg.blob_kind != expect_kind || pg.owner_id != expect_owner ||
                pg.chunk_idx != i || pg.chunk_bytes > kBlobPayloadBytes) return false;
            if (compute_blob_crc(pg) != pg.crc32) return false;
            bytes_out.insert(bytes_out.end(), pg.data, pg.data + pg.chunk_bytes);
        }
        return bytes_out.size() == expected_byte_len;
    }

    static std::vector<FnPageReport> commit_append_transaction(
        const std::filesystem::path& path,
        const OrganomeState& st,
        const std::vector<uint8_t>& full_kraft_bytes,
        bool simulate_barrier1_fsync_failure = false) {
        if (!std::filesystem::exists(path)) {
            init_empty_store(path);
        }

        int fd = ::open(path.c_str(), O_RDWR);
        if (fd < 0) throw std::runtime_error("Cannot open CoW image for append: " + path.string());

        try {
            struct stat st_buf{};
            if (::fstat(fd, &st_buf) != 0) throw std::runtime_error("fstat failed");
            uint64_t file_bytes = static_cast<uint64_t>(st_buf.st_size);

            FnSuperblockPage prev_sb{};
            if (!select_latest_superblock(fd, file_bytes, prev_sb)) {
                throw std::runtime_error("No valid superblock found in CoW image");
            }

            // Always append past any prior committed page AND past any partial torn tail pages
            uint32_t file_ceil_pages = static_cast<uint32_t>((file_bytes + kFnPageBytes - 1u) / kFnPageBytes);
            uint32_t append_cursor = std::max(prev_sb.total_allocated_pages, file_ceil_pages);

            // Recover previous write-once organ extents and verify immutability
            std::vector<uint32_t> prev_dir_words;
            uint32_t wpe = 12u;
            if (!read_dir_chain(fd, prev_sb.organ_dir_root_page, 3u, prev_sb.total_allocated_pages, prev_dir_words, wpe)) {
                throw std::runtime_error("Previous organ directory chain corrupt");
            }
            auto prev_extents = decode_organ_extents(prev_dir_words, wpe);
            std::vector<OrganPageExtent> new_extents = prev_extents;
            std::vector<FnPageReport> reports;

            for (const auto& org : st.organs) {
                bool found = false;
                for (const auto& ex : prev_extents) {
                    if (ex.organ_id == org.id) {
                        found = true;
                        std::vector<uint8_t> existing_bytes;
                        if (!verify_blob_chain(fd, ex.first_page, ex.page_count, ex.byte_len,
                                               1u, org.id, prev_sb.total_allocated_pages, existing_bytes)) {
                            throw std::runtime_error("Existing WriteOnce organ blob failed integrity check");
                        }
                        Sha256 hctx;
                        hctx.update(org.payload_sha256);
                        auto expected_dig = hctx.digest_bytes();
                        if (std::memcmp(expected_dig.data(), ex.payload_sha256.data(), 32u) != 0) {
                            throw std::runtime_error("WriteOnce invariant violated: existing organ SHA mutated!");
                        }
                        break;
                    }
                }
                if (!found) {
                    // Append immutable L2 payload pages strictly once for new organ
                    BitWriter obw;
                    obw.write_nat0(org.id);
                    encode_ast_program(obw, org.ast);
                    obw.write_string(org.payload_sha256);
                    auto opacked = pack_bits(obw.bits());

                    OrganPageExtent nex;
                    nex.organ_id = org.id;
                    nex.first_page = append_cursor;
                    nex.byte_len = static_cast<uint32_t>(opacked.size());
                    nex.page_count = static_cast<uint32_t>((opacked.size() + kBlobPayloadBytes - 1u) / kBlobPayloadBytes);
                    Sha256 hctx;
                    hctx.update(org.payload_sha256);
                    nex.payload_sha256 = hctx.digest_bytes();

                    for (uint32_t i = 0; i < nex.page_count; ++i) {
                        uint32_t pid = append_cursor++;
                        FnBlobPage bpg{};
                        bpg.blob_kind = 1u;
                        bpg.owner_id = org.id;
                        bpg.chunk_idx = i;
                        size_t off = static_cast<size_t>(i) * kBlobPayloadBytes;
                        uint32_t csz = static_cast<uint32_t>(std::min<size_t>(kBlobPayloadBytes, opacked.size() - off));
                        bpg.chunk_bytes = csz;
                        std::memcpy(bpg.data, opacked.data() + off, csz);
                        bpg.crc32 = compute_blob_crc(bpg);
                        pwrite_exact(fd, &bpg, sizeof(bpg), static_cast<uint64_t>(pid) * kFnPageBytes);
                        reports.push_back({pid, "WriteOnceOrganPayload_" + std::to_string(org.id), "write_once_immutable", csz, bpg.crc32});
                    }
                    new_extents.push_back(nex);
                }
            }

            // Append Chained Directories (NO 1018 limit!)
            auto organ_dir_words = encode_organ_extents(new_extents);
            auto organ_dir_pids = write_dir_chain(fd, append_cursor, 3u, st.epoch, 12u, organ_dir_words, reports);

            std::vector<uint32_t> status_words;
            status_words.reserve(st.status_index.size() * 3u);
            for (const auto& s : st.status_index) {
                status_words.push_back(s.organ_id);
                status_words.push_back(static_cast<uint32_t>(s.state));
                status_words.push_back(static_cast<uint32_t>(s.superseded_by));
            }
            auto status_pids = write_dir_chain(fd, append_cursor, 1u, st.epoch, 3u, status_words, reports);

            std::vector<uint32_t> route_words;
            route_words.reserve(st.routing_table.size() * 3u);
            for (const auto& rt : st.routing_table) {
                route_words.push_back(rt.task_idx);
                route_words.push_back(static_cast<uint32_t>(rt.active_organ_id));
                route_words.push_back(static_cast<uint32_t>(rt.fallback_organ_id));
            }
            auto route_pids = write_dir_chain(fd, append_cursor, 2u, st.epoch, 3u, route_words, reports);

            // Append full lossless OrganomeState blob pages
            uint32_t state_root = full_kraft_bytes.empty() ? 0u : append_cursor;
            uint32_t state_pages = static_cast<uint32_t>((full_kraft_bytes.size() + kBlobPayloadBytes - 1u) / kBlobPayloadBytes);
            for (uint32_t i = 0; i < state_pages; ++i) {
                uint32_t pid = append_cursor++;
                FnBlobPage bpg{};
                bpg.blob_kind = 2u;
                bpg.owner_id = 0u;
                bpg.chunk_idx = i;
                size_t off = static_cast<size_t>(i) * kBlobPayloadBytes;
                uint32_t csz = static_cast<uint32_t>(std::min<size_t>(kBlobPayloadBytes, full_kraft_bytes.size() - off));
                bpg.chunk_bytes = csz;
                std::memcpy(bpg.data, full_kraft_bytes.data() + off, csz);
                bpg.crc32 = compute_blob_crc(bpg);
                pwrite_exact(fd, &bpg, sizeof(bpg), static_cast<uint64_t>(pid) * kFnPageBytes);
                reports.push_back({pid, "FullKraftStateBlob", "append_only_snapshot_data", csz, bpg.crc32});
            }

            // Crash-consistency Barrier 1: persist all new data & directory pages before superblock flip
            fsync_checked(fd, simulate_barrier1_fsync_failure);

            uint64_t next_tx = prev_sb.tx_seq + 1ULL;
            uint32_t next_slot = static_cast<uint32_t>(next_tx % 2ULL);
            Sha256 sctx;
            if (!full_kraft_bytes.empty()) sctx.update(full_kraft_bytes.data(), full_kraft_bytes.size());
            auto sdig = sctx.digest_bytes();

            FnSuperblockPage nsb{};
            nsb.slot_idx = next_slot;
            nsb.tx_seq = next_tx;
            nsb.epoch = st.epoch;
            nsb.total_allocated_pages = append_cursor;
            nsb.organ_dir_root_page = organ_dir_pids[0];
            nsb.status_root_page = status_pids[0];
            nsb.routing_root_page = route_pids[0];
            nsb.state_root_page = state_root;
            nsb.state_page_count = state_pages;
            nsb.state_byte_len = full_kraft_bytes.size();
            std::memcpy(nsb.state_sha256, sdig.data(), 32u);
            nsb.crc32 = compute_sb_crc(nsb);
            pwrite_exact(fd, &nsb, sizeof(nsb), static_cast<uint64_t>(next_slot) * kFnPageBytes);

            // Crash-consistency Barrier 2: persist inactive alternating superblock atomic commit
            fsync_checked(fd);
            ::close(fd);

            reports.insert(reports.begin(),
                {next_slot, "Superblock_Tx" + std::to_string(next_tx), "atomic_alternating_cow", 1u, nsb.crc32});
            return reports;
        } catch (...) {
            ::close(fd);
            throw;
        }
    }

    static bool verify_and_recover_raw(
        const std::filesystem::path& path,
        OrganomeState& state_out,
        FnSuperblockPage& sb_out,
        std::vector<uint32_t>& status_words_out,
        std::vector<uint32_t>& route_words_out,
        std::vector<OrganPageExtent>& organ_extents_out) {
        int fd = ::open(path.c_str(), O_RDONLY);
        if (fd < 0) return false;
        try {
            struct stat st_buf{};
            if (::fstat(fd, &st_buf) != 0) { ::close(fd); return false; }
            uint64_t file_bytes = static_cast<uint64_t>(st_buf.st_size);
            if (!select_latest_superblock(fd, file_bytes, sb_out)) { ::close(fd); return false; }

            uint32_t wpe_o = 12u, wpe_s = 3u, wpe_r = 3u;
            std::vector<uint32_t> owords;
            if (!read_dir_chain(fd, sb_out.organ_dir_root_page, 3u, sb_out.total_allocated_pages, owords, wpe_o) ||
                !read_dir_chain(fd, sb_out.status_root_page, 1u, sb_out.total_allocated_pages, status_words_out, wpe_s) ||
                !read_dir_chain(fd, sb_out.routing_root_page, 2u, sb_out.total_allocated_pages, route_words_out, wpe_r)) {
                ::close(fd);
                return false;
            }
            organ_extents_out = decode_organ_extents(owords, owords.empty() ? 12u : wpe_o);

            std::vector<std::vector<uint8_t>> raw_organ_blobs;
            raw_organ_blobs.reserve(organ_extents_out.size());
            for (const auto& ex : organ_extents_out) {
                std::vector<uint8_t> obytes;
                if (!verify_blob_chain(fd, ex.first_page, ex.page_count, ex.byte_len,
                                       1u, ex.organ_id, sb_out.total_allocated_pages, obytes)) {
                    ::close(fd);
                    return false;
                }
                raw_organ_blobs.push_back(std::move(obytes));
            }

            std::vector<uint8_t> packed_state;
            if (!verify_blob_chain(fd, sb_out.state_root_page, sb_out.state_page_count,
                                   sb_out.state_byte_len, 2u, 0u, sb_out.total_allocated_pages, packed_state)) {
                ::close(fd);
                return false;
            }
            Sha256 sctx;
            if (!packed_state.empty()) sctx.update(packed_state.data(), packed_state.size());
            auto sdig = sctx.digest_bytes();
            if (std::memcmp(sdig.data(), sb_out.state_sha256, 32u) != 0) {
                ::close(fd);
                return false;
            }

            if (!packed_state.empty()) {
                auto bits = unpack_bits(packed_state);
                BitReader br(bits);
                state_out = decode_full_organome(br);
                if (!br.at_end()) { ::close(fd); return false; }

                // Cross-layer consistency: verify EVERY independent WriteOnce organ payload page,
                // ActiveStatus directory, and TaskRouting directory matches full-state snapshot!
                if (raw_organ_blobs.size() != state_out.organs.size()) {
                    ::close(fd);
                    return false;
                }
                for (size_t i = 0; i < raw_organ_blobs.size(); ++i) {
                    auto obits = unpack_bits(raw_organ_blobs[i]);
                    BitReader obr(obits);
                    uint32_t dec_id = static_cast<uint32_t>(obr.read_nat0());
                    AstProgram dec_ast = decode_ast_program(obr);
                    std::string dec_psha = obr.read_string();
                    if (!obr.at_end()) { ::close(fd); return false; }
                    bool matched = false;
                    for (const auto& st_org : state_out.organs) {
                        if (st_org.id == dec_id && st_org.ast == dec_ast &&
                            st_org.payload_sha256 == dec_psha) {
                            matched = true;
                            break;
                        }
                    }
                    if (!matched) { ::close(fd); return false; }
                }
                if (status_words_out.size() != state_out.status_index.size() * 3u) {
                    ::close(fd);
                    return false;
                }
                for (size_t i = 0; i < state_out.status_index.size(); ++i) {
                    if (status_words_out[i * 3 + 0] != state_out.status_index[i].organ_id ||
                        status_words_out[i * 3 + 1] != static_cast<uint32_t>(state_out.status_index[i].state) ||
                        status_words_out[i * 3 + 2] != static_cast<uint32_t>(state_out.status_index[i].superseded_by)) {
                        ::close(fd);
                        return false;
                    }
                }
                if (route_words_out.size() != state_out.routing_table.size() * 3u) {
                    ::close(fd);
                    return false;
                }
                for (size_t i = 0; i < state_out.routing_table.size(); ++i) {
                    if (route_words_out[i * 3 + 0] != state_out.routing_table[i].task_idx ||
                        route_words_out[i * 3 + 1] != static_cast<uint32_t>(state_out.routing_table[i].active_organ_id) ||
                        route_words_out[i * 3 + 2] != static_cast<uint32_t>(state_out.routing_table[i].fallback_organ_id)) {
                        ::close(fd);
                        return false;
                    }
                }
            }
            ::close(fd);
            return true;
        } catch (...) {
            ::close(fd);
            return false;
        }
    }

    static bool verify_prefix_pages_immutable(
        const std::filesystem::path& older_path,
        const std::filesystem::path& newer_path,
        uint32_t& checked_pages_out) noexcept {
        checked_pages_out = 0;
        int fdo = ::open(older_path.c_str(), O_RDONLY);
        int fdn = ::open(newer_path.c_str(), O_RDONLY);
        if (fdo < 0 || fdn < 0) {
            if (fdo >= 0) ::close(fdo);
            if (fdn >= 0) ::close(fdn);
            return false;
        }
        bool ok = false;
        do {
            struct stat so{}, sn{};
            if (::fstat(fdo, &so) != 0 || ::fstat(fdn, &sn) != 0) break;
            FnSuperblockPage sbo{}, sbn{};
            if (!select_latest_superblock(fdo, static_cast<uint64_t>(so.st_size), sbo)) break;
            if (!select_latest_superblock(fdn, static_cast<uint64_t>(sn.st_size), sbn)) break;
            if (sbn.total_allocated_pages < sbo.total_allocated_pages) break;

            bool match = true;
            std::array<uint8_t, kFnPageBytes> bo{}, bn{};
            // Every committed data/directory/payload page [2 .. older.total_allocated_pages - 1]
            // MUST remain byte-for-byte identical in the evolved CoW store.
            for (uint32_t pid = 2u; pid < sbo.total_allocated_pages; ++pid) {
                uint64_t off = static_cast<uint64_t>(pid) * kFnPageBytes;
                if (!pread_exact(fdo, bo.data(), kFnPageBytes, off) ||
                    !pread_exact(fdn, bn.data(), kFnPageBytes, off) ||
                    std::memcmp(bo.data(), bn.data(), kFnPageBytes) != 0) {
                    match = false;
                    break;
                }
                ++checked_pages_out;
            }
            ok = match;
        } while (false);
        ::close(fdo);
        ::close(fdn);
        return ok;
    }

    static bool read_raw_dir_pages_only(
        const std::filesystem::path& path,
        FnSuperblockPage& sb_out,
        std::vector<uint32_t>& status_words_out,
        std::vector<uint32_t>& route_words_out) noexcept {
        OrganomeState tmp;
        std::vector<OrganPageExtent> ex;
        return verify_and_recover_raw(path, tmp, sb_out, status_words_out, route_words_out, ex);
    }

    // Direct multi-page directory helper without full state blob (used for >1018 chained entry fault tests)
    static void commit_large_directory_test(
        const std::filesystem::path& path,
        uint32_t epoch,
        const std::vector<uint32_t>& status_words,
        const std::vector<uint32_t>& route_words) {
        init_empty_store(path);
        int fd = ::open(path.c_str(), O_RDWR);
        if (fd < 0) throw std::runtime_error("Cannot open dir test image");
        try {
            struct stat sb_st{};
            ::fstat(fd, &sb_st);
            FnSuperblockPage prev_sb{};
            select_latest_superblock(fd, static_cast<uint64_t>(sb_st.st_size), prev_sb);
            uint32_t cursor = prev_sb.total_allocated_pages;
            std::vector<FnPageReport> rep;
            auto sp = write_dir_chain(fd, cursor, 1u, epoch, 3u, status_words, rep);
            auto rp = write_dir_chain(fd, cursor, 2u, epoch, 3u, route_words, rep);
            ::fsync(fd);
            FnSuperblockPage nsb{};
            nsb.slot_idx = 1u;
            nsb.tx_seq = 1u;
            nsb.epoch = epoch;
            nsb.total_allocated_pages = cursor;
            nsb.status_root_page = sp[0];
            nsb.routing_root_page = rp[0];
            nsb.state_sha256[0] = 0; // SHA of empty bytes = sha256("")
            Sha256 emp;
            auto edig = emp.digest_bytes();
            std::memcpy(nsb.state_sha256, edig.data(), 32u);
            nsb.crc32 = compute_sb_crc(nsb);
            pwrite_exact(fd, &nsb, sizeof(nsb), kFnPageBytes);
            fsync_checked(fd);
            ::close(fd);
        } catch (...) {
            ::close(fd);
            throw;
        }
    }
};

} // namespace fn_exp

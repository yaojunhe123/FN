#pragma once

#include "complete_kraft_codec.hpp"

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

namespace fn_shared {

inline constexpr uint32_t kFnPageBytes      = 4096u;
inline constexpr uint32_t kFnSuperMagic     = 0x464E5342u; // "FNSB"
inline constexpr uint32_t kFnDirMagic       = 0x464E4452u; // "FNDR"
inline constexpr uint32_t kFnBlobMagic      = 0x464E424Cu; // "FNBL"
inline constexpr uint32_t kDirPayloadWords  = 1015u;
inline constexpr uint32_t kBlobPayloadBytes = 4072u;

struct alignas(64) FnSuperblockPage {
    uint32_t magic{kFnSuperMagic};
    uint32_t version{4u};
    uint32_t slot_idx{0u};
    uint32_t epoch{0u};
    uint64_t tx_seq{0u};
    uint32_t total_allocated_pages{2u};
    uint32_t organ_dir_root_page{0u};
    uint32_t status_root_page{0u};
    uint32_t routing_root_page{0u};
    uint32_t state_root_page{0u};
    uint32_t state_page_count{0u};
    uint64_t state_byte_len{0u};
    uint8_t  state_sha256[32]{};
    uint32_t crc32{0u};
    uint8_t  reserved[kFnPageBytes - 96u]{};
};
static_assert(sizeof(FnSuperblockPage) == kFnPageBytes, "FnSuperblockPage must be 4096 bytes");

struct alignas(64) FnDirPage {
    uint32_t magic{kFnDirMagic};
    uint32_t page_kind{0u}; // 1=Status, 2=Routing, 3=WriteOnceOrganDir
    uint32_t epoch{0u};
    uint32_t next_page{0u};
    uint32_t entry_count{0u};
    uint32_t words_per_entry{0u};
    uint32_t word_count{0u};
    uint32_t words[kDirPayloadWords]{};
    uint32_t crc32{0u};
};
static_assert(sizeof(FnDirPage) == kFnPageBytes, "FnDirPage must be 4096 bytes");

struct alignas(64) FnBlobPage {
    uint32_t magic{kFnBlobMagic};
    uint32_t blob_kind{0u}; // 1=WriteOnceOrganL2, 2=FullKraftState
    uint32_t owner_id{0u};
    uint32_t chunk_idx{0u};
    uint32_t chunk_bytes{0u};
    uint8_t  data[kBlobPayloadBytes]{};
    uint32_t crc32{0u};
};
static_assert(sizeof(FnBlobPage) == kFnPageBytes, "FnBlobPage must be 4096 bytes");

struct OrganDirEntry {
    uint32_t organ_id{0u};
    uint32_t birth_epoch{0u};
    uint32_t l2_start_page{0u};
    uint32_t l2_page_count{0u};
    uint32_t l2_byte_len{0u};
    uint8_t  l2_sha256[32]{};
};

struct DecodedOrganL2 {
    uint32_t organ_id{0u};
    uint32_t birth_epoch{0u};
    MutStage mut_stage{MutStage::Plastic};
    TopoKind topo{TopoKind::TensorCompose};
    std::vector<uint32_t> parents{};
    AstProgram ast{};
    std::string ast_sha256{};
};

struct ColdImageInspectResult {
    bool valid{false};
    bool used_fallback_superblock{false};
    uint32_t active_slot{0u};
    uint32_t active_epoch{0u};
    uint64_t tx_seq{0u};
    uint32_t total_pages{0u};
    uint32_t status_root_page{0u};
    uint32_t routing_root_page{0u};
    uint32_t organ_dir_root_page{0u};
    uint32_t payload_start_page{0u};
    uint32_t payload_page_count{0u};
    std::string on_disk_payload_sha256{};
    std::vector<uint8_t> extracted_kraft_bytes{};
    std::vector<OrganDirEntry> organ_dir{};
    std::vector<DecodedOrganL2> decoded_l2_organs{};
    std::vector<uint32_t> status_words{};
    std::vector<uint32_t> route_words{};
    std::string error_reason{};
};

struct PageSummary {
    uint32_t page_id{0u};
    std::string role{};
    std::string mutability{};
    uint32_t entries{0u};
    uint32_t crc32{0u};
};

inline uint32_t compute_sb_crc(const FnSuperblockPage& in) noexcept {
    FnSuperblockPage sb = in;
    sb.crc32 = 0u;
    return crc32_compute(reinterpret_cast<const uint8_t*>(&sb), sizeof(sb));
}

inline uint32_t compute_dir_crc(const FnDirPage& in) noexcept {
    FnDirPage dp = in;
    dp.crc32 = 0u;
    return crc32_compute(reinterpret_cast<const uint8_t*>(&dp), sizeof(dp));
}

inline uint32_t compute_blob_crc(const FnBlobPage& in) noexcept {
    FnBlobPage bp = in;
    bp.crc32 = 0u;
    return crc32_compute(reinterpret_cast<const uint8_t*>(&bp), sizeof(bp));
}

inline bool pread_exact(int fd, void* dst, size_t bytes, uint64_t offset) noexcept {
    auto* p = static_cast<uint8_t*>(dst);
    size_t done = 0u;
    while (done < bytes) {
        ssize_t n = ::pread(fd, p + done, bytes - done, static_cast<off_t>(offset + done));
        if (n < 0) { if (errno == EINTR) continue; return false; }
        if (n == 0) return false;
        done += static_cast<size_t>(n);
    }
    return true;
}

inline void pwrite_exact(int fd, const void* src, size_t bytes, uint64_t offset) {
    const auto* p = static_cast<const uint8_t*>(src);
    size_t done = 0u;
    while (done < bytes) {
        ssize_t n = ::pwrite(fd, p + done, bytes - done, static_cast<off_t>(offset + done));
        if (n < 0) {
            if (errno == EINTR) continue;
            throw std::runtime_error("POSIX pwrite failed on CoW page store");
        }
        done += static_cast<size_t>(n);
    }
}

class FnCowPageStore {
public:
    static std::vector<uint8_t> serialize_organ_l2_bytes(const OrganPayload& o) {
        BitWriter bw;
        bw.push_nat0(o.id);
        bw.push_nat0(o.birth_epoch);
        bw.push_nat0(o.parents.size());
        for (uint32_t pid : o.parents) bw.push_nat0(pid);
        encode_ast(bw, o.ast);
        bw.push_string(o.ast_sha256);
        return pack_kraft_bits(bw.bits);
    }

    static DecodedOrganL2 deserialize_organ_l2_bytes(const std::vector<uint8_t>& packed) {
        auto bits = unpack_kraft_bits(packed);
        BitReader br(bits);
        DecodedOrganL2 d;
        d.organ_id = static_cast<uint32_t>(br.read_nat0());
        d.birth_epoch = static_cast<uint32_t>(br.read_nat0());
        uint64_t np = br.read_nat0();
        d.parents.resize(static_cast<size_t>(np));
        for (uint64_t i = 0u; i < np; ++i) d.parents[static_cast<size_t>(i)] = static_cast<uint32_t>(br.read_nat0());
        d.ast = decode_ast(br);
        d.ast_sha256 = br.read_string();
        if (br.pos != bits.size()) throw std::runtime_error("Trailing bits in Organ L2 payload");
        return d;
    }

    static void init_empty_store(const std::filesystem::path& path) {
        if (path.has_parent_path()) std::filesystem::create_directories(path.parent_path());
        int fd = ::open(path.c_str(), O_RDWR | O_CREAT | O_TRUNC, 0644);
        if (fd < 0) throw std::runtime_error("Cannot init CoW image: " + path.string());
        try {
            std::array<uint8_t, kFnPageBytes> blank{};
            pwrite_exact(fd, blank.data(), kFnPageBytes, kFnPageBytes);

            FnSuperblockPage sb{};
            sb.slot_idx = 0u;
            sb.tx_seq = 0u;
            sb.epoch = 0u;
            sb.total_allocated_pages = 2u;
            auto emp_dig = sha256_bytes_raw(nullptr, 0u);
            std::memcpy(sb.state_sha256, emp_dig.data(), 32u);
            sb.crc32 = compute_sb_crc(sb);
            pwrite_exact(fd, &sb, sizeof(sb), 0u);
            if (::fsync(fd) != 0) throw std::runtime_error("fsync failed in init_empty_store");
            ::close(fd);
        } catch (...) {
            ::close(fd);
            throw;
        }
    }

    static bool select_latest_superblock(
        int fd, uint64_t file_bytes, FnSuperblockPage& chosen_out,
        bool* used_fallback_out = nullptr) noexcept {
        auto try_slot = [&](uint32_t slot, FnSuperblockPage& sb) -> bool {
            if (file_bytes < static_cast<uint64_t>(slot + 1u) * kFnPageBytes) return false;
            if (!pread_exact(fd, &sb, sizeof(sb), static_cast<uint64_t>(slot) * kFnPageBytes)) return false;
            if (sb.magic != kFnSuperMagic || sb.slot_idx != slot || sb.version != 4u) return false;
            if (compute_sb_crc(sb) != sb.crc32) return false;
            if (sb.total_allocated_pages < 2u) return false;
            if (file_bytes < static_cast<uint64_t>(sb.total_allocated_pages) * kFnPageBytes) return false;
            return true;
        };
        FnSuperblockPage a{}, b{};
        bool ok_a = try_slot(0u, a);
        bool ok_b = try_slot(1u, b);
        if (!ok_a && !ok_b) return false;
        if (ok_a && ok_b) {
            chosen_out = (a.tx_seq >= b.tx_seq) ? a : b;
            if (used_fallback_out) *used_fallback_out = false;
        } else {
            chosen_out = ok_a ? a : b;
            if (used_fallback_out) {
                uint32_t other_slot = ok_a ? 1u : 0u;
                std::array<uint8_t, sizeof(FnSuperblockPage)> raw{};
                bool other_nonzero = false;
                if (pread_exact(fd, raw.data(), raw.size(), static_cast<uint64_t>(other_slot) * kFnPageBytes)) {
                    for (uint8_t x : raw) {
                        if (x != 0u) { other_nonzero = true; break; }
                    }
                }
                *used_fallback_out = (chosen_out.tx_seq > 0u || other_nonzero);
            }
        }
        return true;
    }

    static bool read_dir_chain(
        int fd, uint32_t root_page, uint32_t expect_kind,
        uint32_t max_page_limit, std::vector<uint32_t>& words_out, uint32_t& words_per_entry_out) noexcept {
        words_out.clear();
        if (root_page == 0u) return true;
        uint32_t cur = root_page;
        uint32_t hops = 0u;
        while (cur != 0u) {
            if (cur < 2u || cur >= max_page_limit || ++hops > max_page_limit) return false;
            FnDirPage pg{};
            if (!pread_exact(fd, &pg, sizeof(pg), static_cast<uint64_t>(cur) * kFnPageBytes)) return false;
            if (pg.magic != kFnDirMagic || pg.page_kind != expect_kind) return false;
            if (pg.word_count > kDirPayloadWords || compute_dir_crc(pg) != pg.crc32) return false;
            if (hops == 1u) words_per_entry_out = pg.words_per_entry;
            else if (pg.words_per_entry != words_per_entry_out) return false;
            for (uint32_t i = 0u; i < pg.word_count; ++i) words_out.push_back(pg.words[i]);
            cur = pg.next_page;
        }
        return true;
    }

    static std::vector<uint32_t> write_dir_chain(
        int fd, uint32_t& append_cursor, uint32_t page_kind, uint32_t epoch,
        uint32_t words_per_entry, const std::vector<uint32_t>& all_words,
        std::vector<PageSummary>& reports) {
        if (all_words.empty()) return {0u};
        const uint32_t max_entries_per_pg = kDirPayloadWords / words_per_entry;
        const uint32_t chunk_words_cap = max_entries_per_pg * words_per_entry;
        uint32_t num_pages = static_cast<uint32_t>((all_words.size() + chunk_words_cap - 1u) / chunk_words_cap);
        std::vector<uint32_t> pids;
        pids.reserve(num_pages);
        for (uint32_t p = 0u; p < num_pages; ++p) {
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
            for (size_t i = 0u; i < cnt; ++i) pg.words[i] = all_words[off + i];
            pg.crc32 = compute_dir_crc(pg);
            pwrite_exact(fd, &pg, sizeof(pg), static_cast<uint64_t>(pid) * kFnPageBytes);

            std::string role = (page_kind == 1u) ? "ActiveStatusIndex_CoW"
                             : (page_kind == 2u) ? "TaskRoutingTable_CoW"
                                                 : "OrganL2Directory_CoW";
            std::string mut = (page_kind == 3u) ? "append_only_organ_dir" : "versioned_cow_append";
            reports.push_back({pid, role, mut, pg.entry_count, pg.crc32});
        }
        return pids;
    }

    static std::vector<OrganDirEntry> decode_organ_extents(
        const std::vector<uint32_t>& words, uint32_t words_per_entry) {
        std::vector<OrganDirEntry> out;
        if (words.empty()) return out;
        if (words_per_entry != 13u || (words.size() % 13u) != 0u) {
            throw std::runtime_error("Corrupted organ extent directory");
        }
        for (size_t i = 0u; i < words.size(); i += 13u) {
            OrganDirEntry ex;
            ex.organ_id = words[i + 0];
            ex.birth_epoch = words[i + 1];
            ex.l2_start_page = words[i + 2];
            ex.l2_page_count = words[i + 3];
            ex.l2_byte_len = words[i + 4];
            for (size_t k = 0u; k < 8u; ++k) {
                uint32_t w = words[i + 5u + k];
                ex.l2_sha256[k * 4 + 0] = static_cast<uint8_t>((w >> 24) & 0xFFu);
                ex.l2_sha256[k * 4 + 1] = static_cast<uint8_t>((w >> 16) & 0xFFu);
                ex.l2_sha256[k * 4 + 2] = static_cast<uint8_t>((w >> 8) & 0xFFu);
                ex.l2_sha256[k * 4 + 3] = static_cast<uint8_t>(w & 0xFFu);
            }
            out.push_back(ex);
        }
        return out;
    }

    static std::vector<uint32_t> encode_organ_extents(const std::vector<OrganDirEntry>& exs) {
        std::vector<uint32_t> w;
        w.reserve(exs.size() * 13u);
        for (const auto& ex : exs) {
            w.push_back(ex.organ_id);
            w.push_back(ex.birth_epoch);
            w.push_back(ex.l2_start_page);
            w.push_back(ex.l2_page_count);
            w.push_back(ex.l2_byte_len);
            for (size_t k = 0u; k < 8u; ++k) {
                uint32_t wd = (static_cast<uint32_t>(ex.l2_sha256[k * 4 + 0]) << 24) |
                              (static_cast<uint32_t>(ex.l2_sha256[k * 4 + 1]) << 16) |
                              (static_cast<uint32_t>(ex.l2_sha256[k * 4 + 2]) << 8) |
                              static_cast<uint32_t>(ex.l2_sha256[k * 4 + 3]);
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
        if (page_count == 0u) return expected_byte_len == 0u;
        if (first_page < 2u || static_cast<uint64_t>(first_page) + page_count > max_page_limit) return false;
        bytes_out.reserve(static_cast<size_t>(expected_byte_len));
        for (uint32_t i = 0u; i < page_count; ++i) {
            FnBlobPage pg{};
            if (!pread_exact(fd, &pg, sizeof(pg), static_cast<uint64_t>(first_page + i) * kFnPageBytes)) return false;
            if (pg.magic != kFnBlobMagic || pg.blob_kind != expect_kind || pg.owner_id != expect_owner ||
                pg.chunk_idx != i || pg.chunk_bytes > kBlobPayloadBytes) return false;
            if (compute_blob_crc(pg) != pg.crc32) return false;
            bytes_out.insert(bytes_out.end(), pg.data, pg.data + pg.chunk_bytes);
        }
        return bytes_out.size() == expected_byte_len;
    }

    static void seed_posix_clone_if_needed(
        const std::filesystem::path& dst,
        const std::filesystem::path* prev_path_opt) {
        if (prev_path_opt != nullptr && std::filesystem::exists(*prev_path_opt)) {
            if (std::filesystem::exists(dst) && std::filesystem::equivalent(*prev_path_opt, dst)) {
                return;
            }
            ColdImageInspectResult chk = verify_and_extract_cold_image(*prev_path_opt);
            if (!chk.valid) throw std::runtime_error("Previous CoW genome image invalid: " + chk.error_reason);
            if (dst.has_parent_path()) std::filesystem::create_directories(dst.parent_path());
            int in_fd = ::open(prev_path_opt->c_str(), O_RDONLY);
            if (in_fd < 0) throw std::runtime_error("Cannot open previous CoW image");
            int out_fd = ::open(dst.c_str(), O_RDWR | O_CREAT | O_TRUNC, 0644);
            if (out_fd < 0) { ::close(in_fd); throw std::runtime_error("Cannot create seeded CoW image"); }
            try {
                std::array<uint8_t, 65536> buf{};
                uint64_t off = 0u;
                while (true) {
                    ssize_t r = ::read(in_fd, buf.data(), buf.size());
                    if (r < 0) { if (errno == EINTR) continue; throw std::runtime_error("read failed cloning CoW seed"); }
                    if (r == 0) break;
                    pwrite_exact(out_fd, buf.data(), static_cast<size_t>(r), off);
                    off += static_cast<uint64_t>(r);
                }
                if (::fsync(out_fd) != 0) throw std::runtime_error("fsync failed cloning CoW seed");
                ::close(in_fd);
                ::close(out_fd);
            } catch (...) {
                ::close(in_fd);
                ::close(out_fd);
                throw;
            }
        } else if (!std::filesystem::exists(dst)) {
            init_empty_store(dst);
        }
    }

    static std::vector<PageSummary> commit_cow_epoch(
        const std::filesystem::path& path,
        const std::filesystem::path* prev_path_opt,
        const SystemState& state,
        std::vector<uint8_t>& out_kraft_bytes,
        bool simulate_barrier1_fsync_failure = false) {
        seed_posix_clone_if_needed(path, prev_path_opt);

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

            uint32_t file_ceil_pages = static_cast<uint32_t>((file_bytes + kFnPageBytes - 1u) / kFnPageBytes);
            uint32_t append_cursor = std::max(prev_sb.total_allocated_pages, file_ceil_pages);

            std::vector<uint32_t> prev_dir_words;
            uint32_t wpe = 13u;
            if (!read_dir_chain(fd, prev_sb.organ_dir_root_page, 3u, prev_sb.total_allocated_pages, prev_dir_words, wpe)) {
                throw std::runtime_error("Previous organ directory chain corrupt");
            }
            auto prev_extents = decode_organ_extents(prev_dir_words, prev_dir_words.empty() ? 13u : wpe);
            std::vector<OrganDirEntry> next_extents = prev_extents;
            std::vector<PageSummary> summaries;

            for (const auto& o : state.organs) {
                std::vector<uint8_t> l2_bytes = serialize_organ_l2_bytes(o);
                auto expected_dig = sha256_bytes_raw(l2_bytes.data(), l2_bytes.size());
                bool found = false;
                for (const auto& ex : prev_extents) {
                    if (ex.organ_id == o.id) {
                        found = true;
                        std::vector<uint8_t> disk_l2;
                        if (!verify_blob_chain(fd, ex.l2_start_page, ex.l2_page_count, ex.l2_byte_len,
                                               1u, o.id, prev_sb.total_allocated_pages, disk_l2)) {
                            throw std::runtime_error("Existing WriteOnce organ blob corrupted on disk");
                        }
                        auto disk_dig = sha256_bytes_raw(disk_l2.data(), disk_l2.size());
                        if (std::memcmp(expected_dig.data(), ex.l2_sha256, 32u) != 0 ||
                            std::memcmp(disk_dig.data(), ex.l2_sha256, 32u) != 0) {
                            throw std::runtime_error("WriteOnce invariant violated: existing organ payload mutated!");
                        }
                        break;
                    }
                }
                if (!found) {
                    OrganDirEntry nex{};
                    nex.organ_id = o.id;
                    nex.birth_epoch = o.birth_epoch;
                    nex.l2_start_page = append_cursor;
                    nex.l2_byte_len = static_cast<uint32_t>(l2_bytes.size());
                    nex.l2_page_count = static_cast<uint32_t>((l2_bytes.size() + kBlobPayloadBytes - 1u) / kBlobPayloadBytes);
                    if (nex.l2_page_count == 0u) nex.l2_page_count = 1u;
                    std::memcpy(nex.l2_sha256, expected_dig.data(), 32u);

                    for (uint32_t i = 0u; i < nex.l2_page_count; ++i) {
                        uint32_t pid = append_cursor++;
                        FnBlobPage bpg{};
                        bpg.blob_kind = 1u;
                        bpg.owner_id = o.id;
                        bpg.chunk_idx = i;
                        size_t off = static_cast<size_t>(i) * kBlobPayloadBytes;
                        uint32_t csz = (off < l2_bytes.size())
                            ? static_cast<uint32_t>(std::min<size_t>(kBlobPayloadBytes, l2_bytes.size() - off))
                            : 0u;
                        bpg.chunk_bytes = csz;
                        if (csz > 0u) std::memcpy(bpg.data, l2_bytes.data() + off, csz);
                        bpg.crc32 = compute_blob_crc(bpg);
                        pwrite_exact(fd, &bpg, sizeof(bpg), static_cast<uint64_t>(pid) * kFnPageBytes);
                        summaries.push_back({pid, "WriteOnceOrganPayload_" + std::to_string(o.id), "write_once_immutable", csz, bpg.crc32});
                    }
                    next_extents.push_back(nex);
                }
            }

            auto organ_dir_words = encode_organ_extents(next_extents);
            auto organ_dir_pids = write_dir_chain(fd, append_cursor, 3u, state.epoch, 13u, organ_dir_words, summaries);

            std::vector<uint32_t> status_words;
            status_words.reserve(state.status_index.size() * 3u);
            for (const auto& s : state.status_index) {
                status_words.push_back(s.organ_id);
                status_words.push_back(static_cast<uint32_t>(s.mut_stage));
                status_words.push_back((static_cast<uint32_t>(s.knowledge) << 8) | static_cast<uint32_t>(s.active_flag));
            }
            auto status_pids = write_dir_chain(fd, append_cursor, 1u, state.epoch, 3u, status_words, summaries);

            std::vector<uint32_t> route_words;
            route_words.reserve(state.routing_table.size() * 4u);
            for (const auto& rt : state.routing_table) {
                route_words.push_back(rt.task_id);
                route_words.push_back(fnv1a32_str(rt.task_name));
                route_words.push_back(static_cast<uint32_t>(rt.organ_id));
                route_words.push_back(rt.updated_epoch);
            }
            auto route_pids = write_dir_chain(fd, append_cursor, 2u, state.epoch, 4u, route_words, summaries);

            BitWriter sbw;
            encode_system_state(sbw, state);
            out_kraft_bytes = pack_kraft_bits(sbw.bits);
            uint32_t state_root = out_kraft_bytes.empty() ? 0u : append_cursor;
            uint32_t state_pages = static_cast<uint32_t>((out_kraft_bytes.size() + kBlobPayloadBytes - 1u) / kBlobPayloadBytes);
            for (uint32_t i = 0u; i < state_pages; ++i) {
                uint32_t pid = append_cursor++;
                FnBlobPage bpg{};
                bpg.blob_kind = 2u;
                bpg.owner_id = 0u;
                bpg.chunk_idx = i;
                size_t off = static_cast<size_t>(i) * kBlobPayloadBytes;
                uint32_t csz = static_cast<uint32_t>(std::min<size_t>(kBlobPayloadBytes, out_kraft_bytes.size() - off));
                bpg.chunk_bytes = csz;
                std::memcpy(bpg.data, out_kraft_bytes.data() + off, csz);
                bpg.crc32 = compute_blob_crc(bpg);
                pwrite_exact(fd, &bpg, sizeof(bpg), static_cast<uint64_t>(pid) * kFnPageBytes);
                summaries.push_back({pid, "FullKraftStateBlob", "append_only_snapshot_data", csz, bpg.crc32});
            }

            if (simulate_barrier1_fsync_failure) {
                throw std::runtime_error("Simulated Barrier 1 fsync failure before alternating superblock commit");
            }
            if (::fsync(fd) != 0) throw std::runtime_error("Barrier 1 fsync failed");

            uint64_t next_tx = prev_sb.tx_seq + 1ULL;
            uint32_t next_slot = static_cast<uint32_t>(next_tx % 2ULL);
            auto sdig = sha256_bytes_raw(out_kraft_bytes.data(), out_kraft_bytes.size());

            FnSuperblockPage nsb{};
            nsb.slot_idx = next_slot;
            nsb.tx_seq = next_tx;
            nsb.epoch = state.epoch;
            nsb.total_allocated_pages = append_cursor;
            nsb.organ_dir_root_page = organ_dir_pids[0];
            nsb.status_root_page = status_pids[0];
            nsb.routing_root_page = route_pids[0];
            nsb.state_root_page = state_root;
            nsb.state_page_count = state_pages;
            nsb.state_byte_len = out_kraft_bytes.size();
            std::memcpy(nsb.state_sha256, sdig.data(), 32u);
            nsb.crc32 = compute_sb_crc(nsb);
            pwrite_exact(fd, &nsb, sizeof(nsb), static_cast<uint64_t>(next_slot) * kFnPageBytes);

            if (::fsync(fd) != 0) throw std::runtime_error("Barrier 2 fsync failed");
            ::close(fd);

            summaries.insert(summaries.begin(),
                {next_slot, "Superblock_Tx" + std::to_string(next_tx), "atomic_alternating_cow", 1u, nsb.crc32});
            return summaries;
        } catch (...) {
            ::close(fd);
            throw;
        }
    }

    static ColdImageInspectResult verify_and_extract_cold_image(const std::filesystem::path& path) {
        ColdImageInspectResult res;
        if (!std::filesystem::exists(path)) {
            res.error_reason = "File does not exist";
            return res;
        }
        int fd = ::open(path.c_str(), O_RDONLY);
        if (fd < 0) {
            res.error_reason = "Cannot open CoW image";
            return res;
        }
        try {
            struct stat st_buf{};
            if (::fstat(fd, &st_buf) != 0) {
                ::close(fd);
                res.error_reason = "fstat failed";
                return res;
            }
            uint64_t file_bytes = static_cast<uint64_t>(st_buf.st_size);
            FnSuperblockPage sb{};
            bool used_fb = false;
            if (!select_latest_superblock(fd, file_bytes, sb, &used_fb)) {
                ::close(fd);
                res.error_reason = "Both Superblock slots failed CRC/magic/bounds verification";
                return res;
            }

            uint32_t wpe_o = 13u, wpe_s = 3u, wpe_r = 3u;
            std::vector<uint32_t> owords;
            if (!read_dir_chain(fd, sb.organ_dir_root_page, 3u, sb.total_allocated_pages, owords, wpe_o) ||
                !read_dir_chain(fd, sb.status_root_page, 1u, sb.total_allocated_pages, res.status_words, wpe_s) ||
                !read_dir_chain(fd, sb.routing_root_page, 2u, sb.total_allocated_pages, res.route_words, wpe_r)) {
                ::close(fd);
                res.error_reason = "Chained CoW directory verification failed";
                return res;
            }
            res.organ_dir = decode_organ_extents(owords, owords.empty() ? 13u : wpe_o);

            for (const auto& ex : res.organ_dir) {
                std::vector<uint8_t> obytes;
                if (!verify_blob_chain(fd, ex.l2_start_page, ex.l2_page_count, ex.l2_byte_len,
                                       1u, ex.organ_id, sb.total_allocated_pages, obytes)) {
                    ::close(fd);
                    res.error_reason = "WriteOnce organ L2 blob CRC/chain failed for organ " + std::to_string(ex.organ_id);
                    return res;
                }
                auto dig = sha256_bytes_raw(obytes.data(), obytes.size());
                if (std::memcmp(dig.data(), ex.l2_sha256, 32u) != 0) {
                    ::close(fd);
                    res.error_reason = "On-disk Organ L2 SHA-256 mismatch for organ " + std::to_string(ex.organ_id);
                    return res;
                }
                DecodedOrganL2 dl = deserialize_organ_l2_bytes(obytes);
                if (dl.organ_id != ex.organ_id || dl.birth_epoch != ex.birth_epoch ||
                    dl.ast_sha256 != canonical_ast_sha256(dl.ast)) {
                    ::close(fd);
                    res.error_reason = "Decoded Organ L2 metadata/AST SHA mismatch for organ " + std::to_string(ex.organ_id);
                    return res;
                }
                res.decoded_l2_organs.push_back(std::move(dl));
            }

            std::vector<uint8_t> on_disk_payload;
            if (!verify_blob_chain(fd, sb.state_root_page, sb.state_page_count,
                                   sb.state_byte_len, 2u, 0u, sb.total_allocated_pages, on_disk_payload)) {
                ::close(fd);
                res.error_reason = "Full Kraft state blob CRC/chain failed";
                return res;
            }
            auto sdig = sha256_bytes_raw(on_disk_payload.data(), on_disk_payload.size());
            if (std::memcmp(sdig.data(), sb.state_sha256, 32u) != 0) {
                ::close(fd);
                res.error_reason = "On-disk .fngenome payload page SHA-256 mismatch against superblock";
                return res;
            }

            if (sb.state_byte_len > 0u) {
                auto bits = unpack_kraft_bits(on_disk_payload);
                BitReader sbr(bits);
                SystemState disk_state = decode_system_state(sbr);
                if (sbr.pos != bits.size()) {
                    ::close(fd);
                    res.error_reason = "Trailing bits after Kraft SystemState decode";
                    return res;
                }

                // Element-by-element cross-layer correspondence: L2 Organs <-> SystemState.organs
                if (res.decoded_l2_organs.size() != disk_state.organs.size()) {
                    ::close(fd);
                    res.error_reason = "Cross-layer organ count mismatch between L2 directory and Kraft state";
                    return res;
                }
                for (size_t i = 0u; i < disk_state.organs.size(); ++i) {
                    const auto& so = disk_state.organs[i];
                    const DecodedOrganL2* match_dl = nullptr;
                    for (const auto& dl : res.decoded_l2_organs) {
                        if (dl.organ_id == so.id) { match_dl = &dl; break; }
                    }
                    if (!match_dl) {
                        ::close(fd);
                        res.error_reason = "Missing L2 organ entry for organ " + std::to_string(so.id);
                        return res;
                    }
                    if (match_dl->birth_epoch != so.birth_epoch ||
                        match_dl->parents != so.parents ||
                        match_dl->ast != so.ast ||
                        match_dl->ast_sha256 != so.ast_sha256) {
                        ::close(fd);
                        res.error_reason = "Cross-layer L2 organ AST/lineage desync for organ " + std::to_string(so.id);
                        return res;
                    }
                }

                // Element-by-element cross-layer correspondence: StatusIndex & RoutingTable
                if (res.status_words.size() != disk_state.status_index.size() * 3u) {
                    ::close(fd);
                    res.error_reason = "Cross-layer status_index tuple count mismatch";
                    return res;
                }
                for (size_t i = 0u; i < disk_state.status_index.size(); ++i) {
                    const auto& se = disk_state.status_index[i];
                    uint32_t expected_w2 = (static_cast<uint32_t>(se.knowledge) << 8) | static_cast<uint32_t>(se.active_flag);
                    if (res.status_words[i * 3u + 0u] != se.organ_id ||
                        res.status_words[i * 3u + 1u] != static_cast<uint32_t>(se.mut_stage) ||
                        res.status_words[i * 3u + 2u] != expected_w2) {
                        ::close(fd);
                        res.error_reason = "Cross-layer status_index tuple mismatch at index " + std::to_string(i);
                        return res;
                    }
                }
                if (res.route_words.size() != disk_state.routing_table.size() * 4u) {
                    ::close(fd);
                    res.error_reason = "Cross-layer routing_table tuple count mismatch";
                    return res;
                }
                for (size_t i = 0u; i < disk_state.routing_table.size(); ++i) {
                    const auto& rt = disk_state.routing_table[i];
                    if (res.route_words[i * 4u + 0u] != rt.task_id ||
                        res.route_words[i * 4u + 1u] != fnv1a32_str(rt.task_name) ||
                        res.route_words[i * 4u + 2u] != static_cast<uint32_t>(rt.organ_id) ||
                        res.route_words[i * 4u + 3u] != rt.updated_epoch) {
                        ::close(fd);
                        res.error_reason = "Cross-layer routing_table tuple mismatch at index " + std::to_string(i);
                        return res;
                    }
                }
            }

            ::close(fd);
            res.valid = true;
            res.used_fallback_superblock = used_fb;
            res.active_slot = sb.slot_idx;
            res.active_epoch = sb.epoch;
            res.tx_seq = sb.tx_seq;
            res.total_pages = sb.total_allocated_pages;
            res.status_root_page = sb.status_root_page;
            res.routing_root_page = sb.routing_root_page;
            res.organ_dir_root_page = sb.organ_dir_root_page;
            res.payload_start_page = sb.state_root_page;
            res.payload_page_count = sb.state_page_count;
            res.on_disk_payload_sha256 = sha256_bytes_hex(on_disk_payload);
            res.extracted_kraft_bytes = std::move(on_disk_payload);
            return res;
        } catch (const std::exception& ex) {
            ::close(fd);
            res.error_reason = ex.what();
            return res;
        }
    }

    static bool verify_prefix_pages_immutable(
        const std::filesystem::path& older_path,
        const std::filesystem::path& newer_path,
        uint32_t& checked_pages_out) noexcept {
        checked_pages_out = 0u;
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
            if (::fstat(fd, &sb_st) != 0) throw std::runtime_error("fstat failed");
            FnSuperblockPage prev_sb{};
            if (!select_latest_superblock(fd, static_cast<uint64_t>(sb_st.st_size), prev_sb)) {
                throw std::runtime_error("No valid superblock in dir test");
            }
            uint32_t cursor = prev_sb.total_allocated_pages;
            std::vector<PageSummary> rep;
            auto sp = write_dir_chain(fd, cursor, 1u, epoch, 3u, status_words, rep);
            auto rp = write_dir_chain(fd, cursor, 2u, epoch, 3u, route_words, rep);
            if (::fsync(fd) != 0) throw std::runtime_error("Barrier 1 fsync failed");
            FnSuperblockPage nsb{};
            nsb.slot_idx = 1u;
            nsb.tx_seq = 1u;
            nsb.epoch = epoch;
            nsb.total_allocated_pages = cursor;
            nsb.status_root_page = sp[0];
            nsb.routing_root_page = rp[0];
            auto edig = sha256_bytes_raw(nullptr, 0u);
            std::memcpy(nsb.state_sha256, edig.data(), 32u);
            nsb.crc32 = compute_sb_crc(nsb);
            pwrite_exact(fd, &nsb, sizeof(nsb), kFnPageBytes);
            if (::fsync(fd) != 0) throw std::runtime_error("Barrier 2 fsync failed");
            ::close(fd);
        } catch (...) {
            ::close(fd);
            throw;
        }
    }
};

struct CowFaultTestResult {
    std::string id{};
    std::string name{};
    bool pass{false};
    std::string detail{};
};

inline std::vector<CowFaultTestResult> run_live_cow_fault_injection_suite(const std::filesystem::path& deliv_dir) {
    namespace fs = std::filesystem;
    std::vector<CowFaultTestResult> res;
    const fs::path tmp_dir = deliv_dir / "_cow_fault_tmp";
    fs::remove_all(tmp_dir);
    fs::create_directories(tmp_dir);

    auto make_state = [](uint32_t epoch, uint32_t num_organs, const std::string& tag) {
        SystemState st;
        st.epoch = epoch;
        st.stage_name = tag;
        for (uint32_t i = 0u; i < num_organs; ++i) {
            AstProgram a;
            a.param_argc = 1;
            int32_t v = a.add({AstOp::Var, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {-1,-1,-1,-1}});
            int32_t c = a.add({AstOp::Lit, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, static_cast<int64_t>(i + 1u), {-1,-1,-1,-1}});
            a.root = a.add({AstOp::Alu2, static_cast<uint8_t>(AluOp::Add), CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {v, c, -1, -1}});
            std::string sh = canonical_ast_sha256(a);
            st.organs.push_back({i, "cow_org_" + std::to_string(i), MutStage::Ossified, KnowledgeStatus::Verified, TopoKind::TensorCompose, 1u, {}, a, sh, 0u, 0u, 0u});
            st.status_index.push_back({i, MutStage::Ossified, KnowledgeStatus::Verified, 1u, epoch});
            st.routing_table.push_back({i, "cow_task_" + std::to_string(i), static_cast<int32_t>(i), epoch});
        }
        return st;
    };

    // F1: Single Torn Superblock -> Fallback to Previous Committed Slot
    {
        const fs::path p = tmp_dir / "f1_torn_sb.fngenome";
        std::vector<uint8_t> k1, k2;
        FnCowPageStore::commit_cow_epoch(p, nullptr, make_state(1u, 1u, "ep1"), k1);
        FnCowPageStore::commit_cow_epoch(p, &p, make_state(2u, 2u, "ep2"), k2);
        auto pre_chk = FnCowPageStore::verify_and_extract_cold_image(p);

        int fd = ::open(p.c_str(), O_RDWR);
        FnSuperblockPage bad{};
        bad.slot_idx = pre_chk.active_slot;
        bad.crc32 = 0xDEADBEEFu;
        pwrite_exact(fd, &bad, 64u, static_cast<uint64_t>(pre_chk.active_slot) * kFnPageBytes);
        ::close(fd);

        auto post_chk = FnCowPageStore::verify_and_extract_cold_image(p);
        bool ok = post_chk.valid && post_chk.used_fallback_superblock && (post_chk.active_epoch == 1u) && (post_chk.organ_dir.size() == 1u);
        res.push_back({"F1_TornSuperblockFallback", "Recover Last Valid Tx on Torn New Superblock Slot",
                       ok, "recovered_epoch=" + std::to_string(post_chk.active_epoch) + " organs=" + std::to_string(post_chk.organ_dir.size())});
    }

    // F2: Dual Torn Superblock -> Explicit Fail
    {
        const fs::path p = tmp_dir / "f2_dual_torn.fngenome";
        std::vector<uint8_t> k1, k2;
        FnCowPageStore::commit_cow_epoch(p, nullptr, make_state(1u, 1u, "ep1"), k1);
        FnCowPageStore::commit_cow_epoch(p, &p, make_state(2u, 2u, "ep2"), k2);
        int fd = ::open(p.c_str(), O_RDWR);
        std::array<uint8_t, 64> junk{};
        junk.fill(0xAAu);
        pwrite_exact(fd, junk.data(), junk.size(), 0u);
        pwrite_exact(fd, junk.data(), junk.size(), kFnPageBytes);
        ::close(fd);
        auto chk = FnCowPageStore::verify_and_extract_cold_image(p);
        res.push_back({"F2_DualSuperblockCorruptionReject", "Dual-Torn Superblocks Cleanly Rejected",
                       !chk.valid, chk.error_reason});
    }

    // F3: Partial Appended Tail Before Barrier 2 -> Safe Rollback + Clean Next Commit
    {
        const fs::path p = tmp_dir / "f3_partial_tail.fngenome";
        std::vector<uint8_t> k1, k2;
        FnCowPageStore::commit_cow_epoch(p, nullptr, make_state(1u, 1u, "ep1"), k1);
        struct stat st_b{};
        ::stat(p.c_str(), &st_b);
        uint64_t end_off = static_cast<uint64_t>(st_b.st_size);
        int fd = ::open(p.c_str(), O_RDWR);
        std::array<uint8_t, 1234> torn{};
        torn.fill(0x5Cu);
        pwrite_exact(fd, torn.data(), torn.size(), end_off);
        ::close(fd);

        auto rec = FnCowPageStore::verify_and_extract_cold_image(p);
        FnCowPageStore::commit_cow_epoch(p, &p, make_state(2u, 2u, "ep2"), k2);
        auto rec2 = FnCowPageStore::verify_and_extract_cold_image(p);
        bool ok = rec.valid && rec.active_epoch == 1u && rec2.valid && rec2.active_epoch == 2u && rec2.tx_seq == 2u;
        res.push_back({"F3_PartialAppendTailRollback", "Torn Crash Tail Ignored & Subsequent Append Clean",
                       ok, "tx_seq=" + std::to_string(rec2.tx_seq) + " organs=" + std::to_string(rec2.organ_dir.size())});
    }

    // F4: Silent 1-Bit Flip in Data Page -> Rejected by CRC32 + SHA
    {
        const fs::path p = tmp_dir / "f4_bitflip.fngenome";
        std::vector<uint8_t> k1;
        FnCowPageStore::commit_cow_epoch(p, nullptr, make_state(1u, 1u, "ep1"), k1);
        auto chk1 = FnCowPageStore::verify_and_extract_cold_image(p);
        int fd = ::open(p.c_str(), O_RDWR);
        uint8_t b = 0u;
        uint64_t off = static_cast<uint64_t>(chk1.payload_start_page) * kFnPageBytes + 24u;
        pread_exact(fd, &b, 1u, off);
        b ^= 0xFFu;
        pwrite_exact(fd, &b, 1u, off);
        ::close(fd);
        auto chk2 = FnCowPageStore::verify_and_extract_cold_image(p);
        res.push_back({"F4_DataBitFlipRejection", "1-Bit Flip in Committed Data Page Rejected by CRC32+SHA",
                       !chk2.valid, chk2.error_reason});
    }

    // F5: Unbounded Chained Directory (1500 entries) + 120-Organ Append-Only Recovery
    {
        const fs::path p_dir = tmp_dir / "f5_1500_dir.fngenome";
        std::vector<uint32_t> sw, rw;
        for (uint32_t i = 0u; i < 1500u; ++i) {
            sw.push_back(i); sw.push_back(i % 2u); sw.push_back(i + 1u);
            rw.push_back(i); rw.push_back(i * 2u); rw.push_back(i);
        }
        FnCowPageStore::commit_large_directory_test(p_dir, 77u, sw, rw);
        auto chk_dir = FnCowPageStore::verify_and_extract_cold_image(p_dir);

        const fs::path p_org = tmp_dir / "f5_120_organs.fngenome";
        std::vector<uint8_t> k1, k2;
        FnCowPageStore::commit_cow_epoch(p_org, nullptr, make_state(1u, 60u, "ep1_60"), k1);
        FnCowPageStore::commit_cow_epoch(p_org, &p_org, make_state(2u, 120u, "ep2_120"), k2);
        auto chk_org = FnCowPageStore::verify_and_extract_cold_image(p_org);

        bool ok = chk_dir.valid && (chk_dir.status_words == sw) && (chk_dir.route_words == rw) &&
                  chk_org.valid && (chk_org.organ_dir.size() == 120u) && (chk_org.decoded_l2_organs.size() == 120u);
        res.push_back({"F5_UnlimitedChainedDirectoryAndOrgans", "1500-Entry Directory + 120-Organ CoW Append Lossless",
                       ok, "status_entries=" + std::to_string(chk_dir.status_words.size() / 3u) +
                           " organs_l2=" + std::to_string(chk_org.decoded_l2_organs.size())});
    }

    // F6: Barrier 1 fsync Failure Rollback -> Superblock stays on Epoch 1, Subsequent Commit Succeeds
    {
        const fs::path p = tmp_dir / "f6_barrier1_fail.fngenome";
        std::vector<uint8_t> k1, k2, k3;
        FnCowPageStore::commit_cow_epoch(p, nullptr, make_state(1u, 1u, "ep1"), k1);
        bool threw = false;
        try {
            FnCowPageStore::commit_cow_epoch(p, &p, make_state(2u, 2u, "ep2_abort"), k2, true);
        } catch (const std::exception&) {
            threw = true;
        }
        auto after_abort = FnCowPageStore::verify_and_extract_cold_image(p);
        FnCowPageStore::commit_cow_epoch(p, &p, make_state(2u, 2u, "ep2_recover"), k3, false);
        auto after_rec = FnCowPageStore::verify_and_extract_cold_image(p);
        bool ok = threw && after_abort.valid && after_abort.active_epoch == 1u && after_abort.organ_dir.size() == 1u &&
                  after_rec.valid && after_rec.active_epoch == 2u && after_rec.organ_dir.size() == 2u;
        res.push_back({"F6_FsyncBarrierFailureRollback", "Barrier 1 Failure Leaves Previous Tx Intact & Allows Clean Recommit",
                       ok, "abort_epoch=" + std::to_string(after_abort.active_epoch) +
                           " recovered_epoch=" + std::to_string(after_rec.active_epoch)});
    }

    // F7: Cross-Layer Organ AST Desync (Forge L2 Blob CRC + Dir SHA256 while Kraft State holds original AST) -> Rejected
    {
        const fs::path p = tmp_dir / "f7_cross_layer_desync.fngenome";
        std::vector<uint8_t> k1;
        SystemState st = make_state(1u, 1u, "ep1");
        FnCowPageStore::commit_cow_epoch(p, nullptr, st, k1);
        auto pre = FnCowPageStore::verify_and_extract_cold_image(p);

        OrganPayload forged = st.organs[0];
        forged.ast.nodes[1].imm = 999;
        forged.ast_sha256 = canonical_ast_sha256(forged.ast);
        std::vector<uint8_t> forged_l2 = FnCowPageStore::serialize_organ_l2_bytes(forged);
        auto forged_dig = sha256_bytes_raw(forged_l2.data(), forged_l2.size());

        bool ok = false;
        if (pre.valid && !pre.organ_dir.empty() && forged_l2.size() <= kBlobPayloadBytes && pre.organ_dir_root_page >= 2u) {
            int fd = ::open(p.c_str(), O_RDWR);
            const OrganDirEntry& ex = pre.organ_dir[0];
            FnBlobPage bpg{};
            bpg.blob_kind = 1u;
            bpg.owner_id = forged.id;
            bpg.chunk_idx = 0u;
            bpg.chunk_bytes = static_cast<uint32_t>(forged_l2.size());
            std::memcpy(bpg.data, forged_l2.data(), forged_l2.size());
            bpg.crc32 = compute_blob_crc(bpg);
            pwrite_exact(fd, &bpg, sizeof(bpg), static_cast<uint64_t>(ex.l2_start_page) * kFnPageBytes);

            FnDirPage dpg{};
            pread_exact(fd, &dpg, sizeof(dpg), static_cast<uint64_t>(pre.organ_dir_root_page) * kFnPageBytes);
            OrganDirEntry upd = ex;
            upd.l2_byte_len = static_cast<uint32_t>(forged_l2.size());
            std::memcpy(upd.l2_sha256, forged_dig.data(), 32u);
            auto new_words = FnCowPageStore::encode_organ_extents({upd});
            for (size_t i = 0u; i < new_words.size(); ++i) dpg.words[i] = new_words[i];
            dpg.crc32 = compute_dir_crc(dpg);
            pwrite_exact(fd, &dpg, sizeof(dpg), static_cast<uint64_t>(pre.organ_dir_root_page) * kFnPageBytes);
            ::close(fd);

            auto chk = FnCowPageStore::verify_and_extract_cold_image(p);
            ok = !chk.valid && chk.error_reason.find("Cross-layer") != std::string::npos;
            res.push_back({"F7_CrossLayerOrganAstDesyncRejection", "L2 Organ Blob Forgery Caught by Cross-Layer Comparison",
                           ok, chk.error_reason});
        } else {
            res.push_back({"F7_CrossLayerOrganAstDesyncRejection", "L2 Organ Blob Forgery Caught by Cross-Layer Comparison",
                           false, "precondition failed"});
        }
    }

    fs::remove_all(tmp_dir);
    return res;
}

} // namespace fn_shared

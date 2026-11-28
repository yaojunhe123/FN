#pragma once

#include "fn_shared_bridge.hpp"

#include <cstdio>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>

namespace fn_tridomain {

struct AnonymousOrganHandle {
    uint32_t anon_id{0};
    std::string handle_name{};
    fn_shared::AstProgram ast{};
    std::string ast_sha256{};
    uint8_t param_argc{1};
    uint8_t return_arity{1};
    fn_shared::CarrierTag domain_cue_carrier{fn_shared::CarrierTag::Int128};
};

struct PriorExposureRecord {
    uint32_t anon_id{0};
    std::string exposed_field{};
    uint32_t estimated_cue_bits{0};
};

class BlindLearnerBank {
public:
    uint32_t admit_anonymized(const fn_shared::AstProgram& raw_ast) {
        uint32_t aid = 10000u + static_cast<uint32_t>(entries_.size());
        char buf[32];
        std::snprintf(buf, sizeof(buf), "organ_%05u", aid);
        AnonymousOrganHandle h;
        h.anon_id = aid;
        h.handle_name = buf;
        h.ast = raw_ast;
        h.ast_sha256 = fn_shared::canonical_ast_sha256(raw_ast);
        h.param_argc = raw_ast.param_argc;
        h.return_arity = raw_ast.return_arity;
        h.domain_cue_carrier = raw_ast.default_carrier;
        entries_.push_back(h);
        prior_ledger_.push_back({aid, "CarrierTag_" + fn_shared::carrier_name(raw_ast.default_carrier), 2u});
        return aid;
    }

    const std::vector<AnonymousOrganHandle>& blind_view() const noexcept { return entries_; }
    const std::vector<PriorExposureRecord>& prior_exposure_ledger() const noexcept { return prior_ledger_; }

    void save_blind_bank(const std::filesystem::path& path) const {
        fn_shared::BitWriter bw;
        bw.push_nat0(entries_.size());
        for (const auto& h : entries_) {
            bw.push_nat0(h.anon_id);
            bw.push_string(h.handle_name);
            fn_shared::encode_ast(bw, h.ast);
            bw.push_string(h.ast_sha256);
            bw.push_uint(h.param_argc, 8);
            bw.push_uint(h.return_arity, 8);
            bw.push_uint(static_cast<uint64_t>(h.domain_cue_carrier), 3);
        }
        bw.push_nat0(prior_ledger_.size());
        for (const auto& p : prior_ledger_) {
            bw.push_nat0(p.anon_id);
            bw.push_string(p.exposed_field);
            bw.push_nat0(p.estimated_cue_bits);
        }
        fn_shared::write_binary_file(path, fn_shared::pack_kraft_bits(bw.bits));
    }

    static BlindLearnerBank load_blind_bank(const std::filesystem::path& path) {
        std::vector<uint8_t> raw = fn_shared::read_binary_file(path);
        std::vector<uint8_t> bits = fn_shared::unpack_kraft_bits(raw);
        fn_shared::BitReader br(bits);
        BlindLearnerBank bank;
        uint64_t n = br.read_nat0();
        bank.entries_.resize(static_cast<size_t>(n));
        for (uint64_t i = 0; i < n; ++i) {
            auto& h = bank.entries_[static_cast<size_t>(i)];
            h.anon_id = static_cast<uint32_t>(br.read_nat0());
            h.handle_name = br.read_string();
            h.ast = fn_shared::decode_ast(br);
            h.ast_sha256 = br.read_string();
            h.param_argc = static_cast<uint8_t>(br.read_uint(8));
            h.return_arity = static_cast<uint8_t>(br.read_uint(8));
            h.domain_cue_carrier = static_cast<fn_shared::CarrierTag>(br.read_uint(3));
        }
        uint64_t np = br.read_nat0();
        bank.prior_ledger_.resize(static_cast<size_t>(np));
        for (uint64_t i = 0; i < np; ++i) {
            auto& p = bank.prior_ledger_[static_cast<size_t>(i)];
            p.anon_id = static_cast<uint32_t>(br.read_nat0());
            p.exposed_field = br.read_string();
            p.estimated_cue_bits = static_cast<uint32_t>(br.read_nat0());
        }
        if (br.pos != bits.size()) {
            throw std::runtime_error("Trailing bits reading BlindLearnerBank");
        }
        return bank;
    }

private:
    std::vector<AnonymousOrganHandle> entries_{};
    std::vector<PriorExposureRecord> prior_ledger_{};
};

} // namespace fn_tridomain

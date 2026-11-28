#pragma once

#include "fn_shared_bridge.hpp"

#include <cstdio>
#include <string>
#include <vector>

namespace fn_tridomain {

// Strictly anonymous learner-facing handle: ZERO domain origin, ZERO birth_stage, ZERO vault access!
struct AnonymousOrganHandle {
    uint32_t anon_id{0};
    std::string handle_name{};
    fn_shared::AstProgram ast{};
    std::string ast_sha256{};
    uint8_t param_argc{1};
    uint8_t return_arity{1};
    fn_shared::CarrierTag domain_cue_carrier{fn_shared::CarrierTag::Int128};
};

// Track whether carrier metadata gives indirect domain hints (explicitly logged in prior exposure ledger!)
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

private:
    std::vector<AnonymousOrganHandle> entries_{};
    std::vector<PriorExposureRecord> prior_ledger_{};
};

} // namespace fn_tridomain

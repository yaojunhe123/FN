#pragma once

#include "whitebox_snapshot_engine.hpp"
#include <cstdint>
#include <string>
#include <vector>

namespace fn_exp {

enum class AbstractionTier : uint8_t {
    T0_Concrete            = 0,
    T1_PresetPoly          = 1,
    T2_DiscoveredSufficient = 2,
    T3_SynthesizedContract = 3,
};

enum class RelPredStatus : uint8_t { Unchecked = 0, Proven = 1, Refuted = 2, UnknownTimeout = 3 };

struct CrossDomainRelationCertSet {
    uint32_t organ_u{0};
    uint32_t organ_v{0};
    RelPredStatus r1_parametric_schema{RelPredStatus::Unchecked};
    RelPredStatus r2_nontrivial_quotient{RelPredStatus::Unchecked};
    RelPredStatus r3_bijective_conjugacy{RelPredStatus::Unchecked};
    bool          r2_obs_recovery_proven{false};
    bool is_r0_only() const noexcept {
        return r1_parametric_schema != RelPredStatus::Proven &&
               r2_nontrivial_quotient != RelPredStatus::Proven &&
               r3_bijective_conjugacy != RelPredStatus::Proven;
    }
};

struct WriteOnlyOriginLedgerEntry {
    uint32_t    organ_id{0};
    std::string origin_label; // Strictly write-only audit metadata; OpaqueOrganBank never exposes it!
};

class OpaqueOrganBank {
public:
    uint32_t commit_anonymous(const OrganPayload& o, const std::string& write_only_origin) {
        OrganPayload copy = o;
        copy.name = "organ_" + std::to_string(10000u + copy.id).substr(0);
        organs_.push_back(copy);
        origins_write_only_.push_back({copy.id, write_only_origin});
        return copy.id;
    }
    const std::vector<OrganPayload>& blind_view() const noexcept { return organs_; }
    const std::vector<WriteOnlyOriginLedgerEntry>& audit_export_only() const noexcept { return origins_write_only_; }
private:
    std::vector<OrganPayload> organs_;
    std::vector<WriteOnlyOriginLedgerEntry> origins_write_only_;
};

} // namespace fn_exp

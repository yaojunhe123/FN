#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace fn_forensics_vault {

struct OriginVaultEntry {
    uint32_t anon_id{0};
    std::string anonymous_handle{};
    std::string true_origin_domain{};
    std::string birth_stage{};
    std::string ast_sha256{};
};

// Held strictly by independent verification/forensics harness, NEVER linked into learner/unifier logic!
class OriginAuditVault {
public:
    void record(uint32_t anon_id, const std::string& handle,
                const std::string& domain_origin, const std::string& stage,
                const std::string& ast_sha256) {
        entries_.push_back({anon_id, handle, domain_origin, stage, ast_sha256});
    }

    const std::vector<OriginVaultEntry>& entries() const noexcept { return entries_; }

private:
    std::vector<OriginVaultEntry> entries_{};
};

} // namespace fn_forensics_vault

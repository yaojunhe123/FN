#pragma once

#include "coldstart_10gate_verifier.hpp"

#include <filesystem>
#include <sstream>
#include <string>
#include <vector>

namespace fn_shared {

struct SabotageCaseResult {
    int id{0};
    std::string attack_name{};
    int target_gate{0};
    std::string expected_outcome{};
    std::string observed_outcome{};
    bool rejected_as_expected{false};
    std::string detail{};
};

inline void rehash_snapshot_manifest(const std::filesystem::path& dir) {
    std::vector<std::filesystem::path> all_files;
    for (const auto& e : std::filesystem::recursive_directory_iterator(dir)) {
        if (e.is_regular_file() && e.path().filename() != "snapshot.sha256") all_files.push_back(e.path());
    }
    std::sort(all_files.begin(), all_files.end());
    std::ostringstream man;
    for (const auto& fp : all_files) {
        man << sha256_file(fp) << "  " << std::filesystem::relative(fp, dir).generic_string() << "\n";
    }
    write_text_file(dir / "snapshot.sha256", man.str());
}

inline bool run_10_negative_sabotage_suite(
    const std::filesystem::path& s00_dir,
    const std::filesystem::path& pre_dir,
    const std::filesystem::path& post_dir,
    const std::filesystem::path& constitution_dir,
    bool expect_physx_51,
    const std::filesystem::path& work_tmp_root,
    const std::filesystem::path& report_out_dir,
    const std::filesystem::path* replay_cli_opt = nullptr) {
    std::filesystem::remove_all(work_tmp_root);
    std::filesystem::create_directories(work_tmp_root);
    std::vector<SabotageCaseResult> results;

    auto clone_snap = [&](const std::filesystem::path& src, const std::string& tag) {
        std::filesystem::path dst = work_tmp_root / tag;
        std::filesystem::copy(src, dst, std::filesystem::copy_options::recursive | std::filesystem::copy_options::overwrite_existing);
        return dst;
    };

    // Attack 1: Remove required non-stub file (Gate 1 & 5)
    {
        auto c = clone_snap(post_dir, "atk1_missing_file");
        std::filesystem::remove(c / "algebra.json");
        auto r = verify_snapshot_10gates(c, constitution_dir, &s00_dir, false, expect_physx_51, &pre_dir, "atk1", replay_cli_opt, false);
        bool rej = (!r.all_implemented_passed && r.gates[0].status == "FAIL");
        results.push_back({1, "Delete algebra.json in snapshot", 1, "REJECT_FAIL", r.gates[0].status, rej, r.gates[0].detail});
    }

    // Attack 2: Flip 1 byte inside .fngenome payload page WHILE keeping genome.kraft.bin untouched AND re-hashing manifest (Gate 2)
    {
        auto c = clone_snap(post_dir, "atk2_fngenome_payload_bitflip");
        ColdImageInspectResult ci = FnCowPageStore::verify_and_extract_cold_image(c / "genome.fngenome");
        auto img = read_binary_file(c / "genome.fngenome");
        size_t off = static_cast<size_t>(ci.payload_start_page) * kFnPageBytes + 24u;
        img[off] ^= 0x5Au;
        write_binary_file(c / "genome.fngenome", img);
        rehash_snapshot_manifest(c);
        auto r = verify_snapshot_10gates(c, constitution_dir, &s00_dir, false, expect_physx_51, &pre_dir, "atk2", replay_cli_opt, false);
        bool rej = (!r.all_implemented_passed && r.gates[1].status == "FAIL");
        results.push_back({2, "1B payload flip in .fngenome (genome.kraft.bin intact + manifest rehashed)", 2, "REJECT_FAIL", r.gates[1].status, rej, r.gates[1].detail});
    }

    // Attack 3: Crash recovery fallback on single torn superblock PASSES, dual torn superblock REJECTED (Gate 2)
    {
        auto c1 = clone_snap(post_dir, "atk3a_single_sb_torn");
        ColdImageInspectResult ci = FnCowPageStore::verify_and_extract_cold_image(c1 / "genome.fngenome");
        if (ci.active_epoch > 0u) {
            auto img = read_binary_file(c1 / "genome.fngenome");
            uint32_t bad_slot = ci.active_slot;
            img[static_cast<size_t>(bad_slot) * kFnPageBytes + 16u] ^= 0xFFu;
            write_binary_file(c1 / "genome.fngenome", img);
            auto ci_fb = FnCowPageStore::verify_and_extract_cold_image(c1 / "genome.fngenome");
            img[static_cast<size_t>(1u - bad_slot) * kFnPageBytes + 16u] ^= 0xFFu;
            write_binary_file(c1 / "genome.fngenome", img);
            auto ci_both = FnCowPageStore::verify_and_extract_cold_image(c1 / "genome.fngenome");
            bool ok = (ci_fb.valid && ci_fb.used_fallback_superblock && !ci_both.valid);
            results.push_back({3, "Torn Superblock fallback recovery vs dual-slot corruption", 2, "FALLBACK_PASS_DUAL_REJECT",
                               ok ? "FALLBACK_PASS_DUAL_REJECT" : "UNEXPECTED", ok,
                               "fallback_epoch=" + std::to_string(ci_fb.active_epoch) + " dual=" + ci_both.error_reason});
        } else {
            results.push_back({3, "Torn Superblock test", 2, "REJECT_FAIL", "SKIPPED_EPOCH0", false, "epoch==0"});
        }
    }

    // Attack 4: Tamper executable.so fn_native_eval_full output AND poison AST opcode in codegen (Gate 3 & Codegen)
    {
        auto c = clone_snap(post_dir, "atk4_bad_so");
        std::filesystem::path bad_cpp = work_tmp_root / "bad_mod.cpp";
        write_text_file(bad_cpp,
            "#include <cstdint>\nextern \"C\" {\n"
            "struct FnNativeFullI128 { uint64_t lo; int64_t hi; };\n"
            "struct FnNativeFullVal { uint8_t carrier; uint8_t arity; uint8_t is_rat; uint8_t is_iv; uint64_t modulus; "
            "FnNativeFullI128 lanes[4]; FnNativeFullI128 rat_num[4]; FnNativeFullI128 rat_den[4]; FnNativeFullI128 iv_lo[4]; FnNativeFullI128 iv_hi[4]; };\n"
            "int64_t fn_native_eval(uint32_t, int64_t, int64_t, int32_t* st) { if (st) *st = 0; return -999999999LL; }\n"
            "void fn_native_eval_rat(uint32_t, int64_t, int64_t, int64_t, int64_t, int64_t* n, int64_t* d, int32_t* st) { if (st) *st = 0; if (n) *n = -999999999LL; if (d) *d = 1; }\n"
            "int32_t fn_native_eval_full(uint32_t, const FnNativeFullVal*, uint32_t, const int64_t*, uint32_t, FnNativeFullVal* out) { if (out) { *out = {}; out->arity = 1; out->lanes[0] = {123456789ULL, 0}; } return 0; }\n"
            "}\n");
        std::string cmd = "g++ -std=c++20 -O2 -shared -fPIC \"" + bad_cpp.string() + "\" -o \"" + (c / "executable.so").string() + "\"";
        int rc = std::system(cmd.c_str());
        bool codegen_refused = false;
        try {
            SystemState bad_st;
            OrganPayload op; op.id = 99u; op.ast.param_argc = 1;
            op.ast.nodes.push_back({static_cast<AstOp>(99), 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {-1,-1,-1,-1}});
            op.ast.root = 0;
            bad_st.organs.push_back(op);
            (void)emit_native_cpp_module(bad_st);
        } catch (const std::exception&) {
            codegen_refused = true;
        }
        auto r = verify_snapshot_10gates(c, constitution_dir, &s00_dir, false, expect_physx_51, &pre_dir, "atk4", replay_cli_opt, false);
        bool rej = (rc == 0 && codegen_refused && r.gates[2].status == "FAIL");
        results.push_back({4, "Poisoned executable.so fn_native_eval_full + corrupt AST codegen refusal", 3, "REJECT_FAIL", r.gates[2].status, rej, r.gates[2].detail});
    }

    // Attack 5: Tamper 1 hex nibble inside events/event_stream.jsonl payload (Gate 4)
    {
        auto c = clone_snap(post_dir, "atk5_tamper_event_hex");
        std::string ev = read_text_file(c / "events" / "event_stream.jsonl");
        size_t pos = ev.find("payload_kraft_hex");
        if (pos != std::string::npos) {
            size_t hpos = ev.find('"', pos + 20u);
            if (hpos != std::string::npos && hpos + 5 < ev.size()) {
                ev[hpos + 4] = (ev[hpos + 4] == '0') ? '1' : '0';
            }
        }
        write_text_file(c / "events" / "event_stream.jsonl", ev);
        auto r = verify_snapshot_10gates(c, constitution_dir, &s00_dir, false, expect_physx_51, &pre_dir, "atk5", replay_cli_opt, false);
        bool rej = (r.gates[3].status == "FAIL");
        results.push_back({5, "1-nibble tamper in events/event_stream.jsonl payload_kraft_hex", 4, "REJECT_FAIL", r.gates[3].status, rej, r.gates[3].detail});
    }

    // Attack 6: Modify snapshot JSON OR inject unlisted file without manifest match (Gate 5)
    {
        auto c = clone_snap(post_dir, "atk6_unhashed_json_edit");
        std::string al = read_text_file(c / "algebra.json");
        al += " ";
        write_text_file(c / "algebra.json", al);
        auto r = verify_snapshot_10gates(c, constitution_dir, &s00_dir, false, expect_physx_51, &pre_dir, "atk6", replay_cli_opt, false);
        bool rej = (r.gates[4].status == "FAIL");
        results.push_back({6, "Unhashed edit to algebra.json rejected by Gate 5", 5, "REJECT_FAIL", r.gates[4].status, rej, r.gates[4].detail});
    }

    // Attack 7: Truncate genome.kraft.bin (Gate 2 & 6)
    {
        auto c = clone_snap(post_dir, "atk7_truncate_kraft");
        auto kb = read_binary_file(c / "genome.kraft.bin");
        if (kb.size() > 4u) kb.resize(kb.size() - 4u);
        write_binary_file(c / "genome.kraft.bin", kb);
        auto r = verify_snapshot_10gates(c, constitution_dir, &s00_dir, false, expect_physx_51, &pre_dir, "atk7", replay_cli_opt, false);
        bool rej = (r.gates[1].status == "FAIL" && r.gates[5].status == "FAIL");
        results.push_back({7, "Truncate genome.kraft.bin by 4 bytes", 6, "REJECT_FAIL", r.gates[5].status, rej, r.gates[5].detail});
    }

    // Attack 8: Forge CertAttached HMAC receipt (Authority gate) + break persisted certs.json / .lean binding (Gate 7)
    {
        auto c = clone_snap(post_dir, "atk8_bad_cert_sha");
        write_text_file(c / "proof_certificates" / "certs.json", "{\"certificates\": [{\"cert_id\": \"forged\", \"organ_id\": 0, \"target_ast_sha256\": \"0000\", \"lean_theorem\": \"TODO\"}]}");
        rehash_snapshot_manifest(c);
        auto r = verify_snapshot_10gates(c, constitution_dir, &s00_dir, false, expect_physx_51, &pre_dir, "atk8", replay_cli_opt, false);

        bool forged_hmac_rejected = false;
        try {
            ColdImageInspectResult ci = FnCowPageStore::verify_and_extract_cold_image(post_dir / "genome.fngenome");
            auto bits = unpack_kraft_bits(ci.extracted_kraft_bytes);
            BitReader br(bits);
            SystemState st_atk = decode_system_state(br);
            TrustedProofRegistry empty_reg;
            if (!st_atk.organs.empty()) {
                EvolutionEvent fev;
                fev.seq_no = 9999u;
                fev.event_id = "atk8_forged_cert";
                fev.type = EventType::CertAttached;
                fev.target_id = st_atk.organs[0].id;
                fev.cert.organ_id = st_atk.organs[0].id;
                fev.cert.target_ast_sha256 = st_atk.organs[0].ast_sha256;
                fev.cert.spec_kind = CertSpecKind::ModM_GroupAdd;
                fev.cert.cert_id = "forged_cert";
                fev.cert.evidence_level = EvidenceLevel::UniversalDomainProved;
                fev.cert.semantic = CertGrade::LeanProved;
                fev.cert.lean_verified = true;
                fev.cert.referee_receipt_sha256 = std::string(64u, 'a');
                apply_evolution_event(st_atk, fev, empty_reg);
            }
        } catch (const std::exception&) {
            forged_hmac_rejected = true;
        }
        bool p01_rfl_rejected = false;
        try {
            ColdImageInspectResult ci = FnCowPageStore::verify_and_extract_cold_image(post_dir / "genome.fngenome");
            auto bits = unpack_kraft_bits(ci.extracted_kraft_bytes);
            BitReader br(bits);
            SystemState st_p01 = decode_system_state(br);
            RefereeTaskSpecRegistry spec_reg;
            std::string serr;
            if (!st_p01.certs.empty() && load_track_referee_registry_for_constitution(constitution_dir, spec_reg, serr)) {
                const FourCertRecord& pc = st_p01.certs[0];
                const OrganPayload* po = nullptr;
                for (const auto& o : st_p01.organs) if (o.id == pc.organ_id) { po = &o; break; }
                std::filesystem::path orig_lean = post_dir / "proof_certificates" / (pc.cert_id + ".lean");
                if (po && std::filesystem::exists(orig_lean)) {
                    std::string rfl_src = read_text_file(orig_lean);
                    size_t thm_pos = rfl_src.find("theorem _authority_sig_bind");
                    size_t end_pos = rfl_src.find("\nend FNUntrustedCertProof");
                    if (thm_pos != std::string::npos && end_pos != std::string::npos) {
                        rfl_src.replace(thm_pos, end_pos - thm_pos, "theorem _authority_sig_bind (n : Nat) : n = n := rfl\n");
                        std::filesystem::path rfl_lean = work_tmp_root / "atk8_p01_rfl.lean";
                        write_text_file(rfl_lean, rfl_src);
                        TrustedProofRegistry p01_reg;
                        RefereeTaskSpecRegistry st_reg = spec_reg.for_stage(st_p01.stage_name);
                        std::string perr;
                        p01_rfl_rejected = !TrustedProofAuthority::reverify_persisted_cert_and_register(
                            rfl_lean, *po, st_p01.organs, pc, constitution_dir, st_reg, p01_reg, &perr);
                    }
                }
            }
        } catch (...) {}

        bool rej = (r.gates[6].status == "FAIL") && forged_hmac_rejected && p01_rfl_rejected;
        results.push_back({8, "Forged HMAC + P0-01 irrelevant (n=n:=rfl) theorem + broken certs.json rejected", 7, "REJECT_FAIL", r.gates[6].status, rej,
                           r.gates[6].detail + " p01_rfl_rej=" + (p01_rfl_rejected ? "true" : "false")});
    }

    // Attack 9: S00 organ injection + Core11 MemoryOp TrapTierViolation + WhileLoop constant variant TrapVariant (Gate 9 & VM)
    {
        auto c = clone_snap(s00_dir, "atk9_s00_inject");
        write_text_file(c / "manifest.json", "{\"num_organs\": 1, \"num_laws\": 0}");
        auto r = verify_snapshot_10gates(c, constitution_dir, nullptr, true, expect_physx_51, nullptr, "atk9", replay_cli_opt, false);

        AstProgram tier_bad; tier_bad.dsl_tier = DslTier::Core11;
        int32_t c4 = tier_bad.add({AstOp::Lit, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 4, {-1,-1,-1,-1}});
        tier_bad.root = tier_bad.add({AstOp::AllocBuf, 0, CarrierTag::Int128, DslTier::Memory15, 0, -1, 0, 0, {c4, -1, -1, -1}});
        auto vm_tier = eval_ast(tier_bad, {});

        AstProgram var_bad; var_bad.dsl_tier = DslTier::Core11;
        int32_t c1 = var_bad.add({AstOp::Lit, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 1, {-1,-1,-1,-1}});
        int32_t va = var_bad.add({AstOp::Var, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {-1,-1,-1,-1}});
        var_bad.root = var_bad.add({AstOp::WhileLoop, 0, CarrierTag::Int128, DslTier::Core11, 0, -1, 0, 0, {c1, c1, va, c1}});
        auto vm_var = eval_ast(var_bad, {});

        bool rej = (r.gates[8].status == "FAIL" &&
                    vm_tier.status == ExecStatus::TrapTierViolation &&
                    vm_var.status == ExecStatus::TrapVariant);
        results.push_back({9, "S00 organ injection + Core11 AllocBuf TrapTierViolation + WhileLoop TrapVariant", 9, "REJECT_FAIL",
                           r.gates[8].status, rej,
                           std::string(exec_status_name(vm_tier.status)) + " / " + exec_status_name(vm_var.status)});
    }

    // Attack 10: Mutate immutable Organ#0 L2 payload page inside fixture_post/genome.fngenome (Gate 10 & Gate 2)
    {
        auto c = clone_snap(post_dir, "atk10_mutate_l2_page");
        ColdImageInspectResult ci = FnCowPageStore::verify_and_extract_cold_image(c / "genome.fngenome");
        if (!ci.organ_dir.empty()) {
            auto img = read_binary_file(c / "genome.fngenome");
            size_t l2_off = static_cast<size_t>(ci.organ_dir[0].l2_start_page) * kFnPageBytes + 24u;
            img[l2_off] ^= 0xFFu;
            write_binary_file(c / "genome.fngenome", img);
            rehash_snapshot_manifest(c);
            auto r = verify_snapshot_10gates(c, constitution_dir, &s00_dir, false, expect_physx_51, &pre_dir, "atk10", replay_cli_opt, false);
            bool rej = (r.gates[9].status == "FAIL" && r.gates[1].status == "FAIL");
            results.push_back({10, "Mutate Organ#0 immutable L2 page inside post .fngenome (manifest rehashed)", 10, "REJECT_FAIL",
                               r.gates[9].status, rej, r.gates[9].detail});
        } else {
            results.push_back({10, "Mutate L2 page", 10, "REJECT_FAIL", "NO_ORGANS", false, "organ_dir empty"});
        }
    }

    std::filesystem::remove_all(work_tmp_root);

    bool all_ok = true;
    std::ostringstream js, md;
    js << "{\n  \"suite\": \"Phase0_Mandatory_10_Attack_Negative_Suite\",\n  \"cases\": [\n";
    md << "# Negative & Sabotage Verification Report (10 Attacks)\n\n"
       << "| ID | Sabotage Attack | Target Gate | Expected | Observed | Caught? | Detail |\n"
       << "| :---: | :--- | :---: | :---: | :---: | :---: | :--- |\n";
    for (size_t i = 0; i < results.size(); ++i) {
        const auto& c = results[i];
        if (!c.rejected_as_expected) all_ok = false;
        js << "    {\"id\": " << c.id << ", \"attack\": \"" << escape_json(c.attack_name) << "\""
           << ", \"target_gate\": " << c.target_gate
           << ", \"expected\": \"" << c.expected_outcome << "\", \"observed\": \"" << c.observed_outcome << "\""
           << ", \"caught\": " << (c.rejected_as_expected ? "true" : "false")
           << ", \"detail\": \"" << escape_json(c.detail) << "\"}" << (i + 1 < results.size() ? "," : "") << "\n";
        md << "| " << c.id << " | " << c.attack_name << " | Gate " << c.target_gate
           << " | `" << c.expected_outcome << "` | `" << c.observed_outcome << "` | "
           << (c.rejected_as_expected ? "**CAUGHT**" : "MISSED") << " | `" << c.detail << "` |\n";
    }
    js << "  ],\n  \"all_sabotage_caught\": " << (all_ok ? "true" : "false") << "\n}\n";
    write_text_file(report_out_dir / "NEGATIVE_SABOTAGE_REPORT.json", js.str());
    write_text_file(report_out_dir / "NEGATIVE_SABOTAGE_REPORT.md", md.str());
    return all_ok;
}

} // namespace fn_shared

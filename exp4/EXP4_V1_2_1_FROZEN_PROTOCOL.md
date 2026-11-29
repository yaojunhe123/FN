# FN Exp4 v1.2.1 Execution Protocol (Gate G5-0 Prototype)

- **Branch / Base**: `exp4-g5-0` from `02c4376567116b48adee6383f82335198675fa2b` (isolated from `main`).
- **Formal Blind Run Status**: `NOT_STARTED_AWAITING_APPROVAL`.
- **Mandate #3 Shared-Proof Integration Blocker**: `ACTIVE` (Exp4 remains quarantined from `main`).
- **C0 Kernel Boundary**: Standalone `-static` ELF inside `CLONE_NEWUSER|CLONE_NEWNS` + `pivot_root`, `/h_syn` RO (`TaskPracticeTrace` only), `/h_val` `ENOENT`, 40-byte `ReplaySummaryWire40` IPC.
- **Co-Primary Statistical Design**: Paired-seed (`S=20`) Hall-calibrated Studentized Bootstrap-t (`R=100,000`), FWER `0.01`, co-primary alpha `0.005`, Gate C2 4-hypothesis Holm step-down, SESOI `Delta_Y >= +0.05` & cost ratio `<= 0.85`.

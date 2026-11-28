# Phase 0 POSIX CoW Fault-Injection Report (exp3)

- **F1_TornSuperblockFallback** (Recover Last Validtx on Torn New Superblock Slot): **PASS** (`recovered_epoch=1 organs=1`)
- **F2_DualSuperblockCorruptionReject** (Dual-Torn Superblocks Cleanly Rejected): **PASS** (`Both Superblock slots failed CRC/magic/bounds verification`)
- **F3_PartialAppendTailRollback** (Torn Crash Tail Ignored & Subsequent Append Clean): **PASS** (`tx_seq=2 organs=2`)
- **F4_DataBitFlipRejection** (1-Bit Flip in Committed Data Page Rejected by CRC32+SHA): **PASS** (`Full Kraft state blob CRC/chain failed`)
- **F5_UnlimitedChainedDirectory** (1500-Entry Chained CoW Directory (>250 & >1018 Caps) Lossless): **PASS** (`status_entries=1500 route_entries=1500`)
- **F6_Over64OrganChainedDir** (120-Organ CoW Append (>64 Organ Cap) + Full Recovery): **PASS** (`organ_dir_entries=120`)

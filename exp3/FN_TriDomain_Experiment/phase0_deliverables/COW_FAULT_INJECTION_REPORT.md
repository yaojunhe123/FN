# Phase 0 POSIX CoW Fault-Injection Report (exp3)

- **F1_TornSuperblockFallback** (Recover Last Valid Tx on Torn New Superblock Slot): **PASS** (`recovered_epoch=1 organs=1`)
- **F2_DualSuperblockCorruptionReject** (Dual-Torn Superblocks Cleanly Rejected): **PASS** (`Both Superblock slots failed CRC/magic/bounds verification`)
- **F3_PartialAppendTailRollback** (Torn Crash Tail Ignored & Subsequent Append Clean): **PASS** (`tx_seq=2 organs=2`)
- **F4_DataBitFlipRejection** (1-Bit Flip in Committed Data Page Rejected by CRC32+SHA): **PASS** (`Full Kraft state blob CRC/chain failed`)
- **F5_UnlimitedChainedDirectoryAndOrgans** (1500-Entry Directory + 120-Organ CoW Append Lossless): **PASS** (`status_entries=1500 organs_l2=120`)
- **F6_FsyncBarrierFailureRollback** (Barrier 1 Failure Leaves Previous Tx Intact & Allows Clean Recommit): **PASS** (`abort_epoch=1 recovered_epoch=2`)
- **F7_CrossLayerOrganAstDesyncRejection** (L2 Organ Blob Forgery Caught by Cross-Layer Comparison): **PASS** (`Cross-layer L2 organ AST/lineage desync for organ 0`)

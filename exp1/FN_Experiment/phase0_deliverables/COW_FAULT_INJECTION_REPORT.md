# Phase 0 CoW Persistence & Crash/Corruption Fault-Injection Report

- **F1_AppendPrefixImmutability** (Multi-Epoch Append Prefix-Page Byte Identity): **PASS** (`identical_prefix_pages=4`)
- **F2_TornEOFTailRecovery** (Recovery After Uncommitted Partial 1733B Tail Write): **PASS** (`cleanly recovered epoch=11`)
- **F3_SuperblockRollbackFallback** (Corrupted Newer Superblock Falls Back to Prior Valid Slot): **PASS** (`recovered_tx_seq=1 expected=1`)
- **F4_DataBitFlipRejection** (Silent Bit-Flip in Committed Data Page Rejected by CRC32+SHA): **PASS** (`corruption cleanly rejected`)
- **F5_UnlimitedChainedDirectory** (1500-Entry Chained CoW Directory (>1018 Cap) Lossless): **PASS** (`status_entries=1500 route_entries=1500`)
- **F6_FsyncBarrierFailureRollback** (fsync Failure Throws Exception & Leaves Prior Superblock Intact): **PASS** (`threw=true recovered_tx=1`)
- **F7_CrossLayerOrganAstDesyncRejection** (Independent L2 Organ Extent AST vs Full State Desync Rejected): **PASS** (`cross-layer desync cleanly rejected`)

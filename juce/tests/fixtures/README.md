# Test fixtures

| File | Content | Used by |
|---|---|---|
| `single_patch_oberheim.syx` | Real Xpander single-patch program dump (399 bytes, program 99, name "OBERHEIM") followed by a 7-byte page-select SysEx; copied from `Xplorer/oberheim.syx` | RQ-TST-002 round-trips, RQ-MOD-022/041/043 |
| `multi_patches_backup.syx` | The 100 multi patches of a real Xpander, taken from FACT-BKP-001; most were never programmed and hold values out of range | RQ-MLT-014 |
| `multi_patch_witness_1.syx`, `multi_patch_witness_2.syx` | Two multi patches set by hand on the panel, FACT-MSR-047 and FACT-MSR-054 | RQ-MLT-004 to RQ-MLT-014 |

Expected byte vectors for generated SysEx (RQ-TST-003) are transcribed from the
C# reference sources (no .NET runtime in the build environment); each vector
cites the reference file/line it was derived from.

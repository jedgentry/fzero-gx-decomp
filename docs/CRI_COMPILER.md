# Missing CRI compiler behaviour (ADX decoders)

CRI Middleware built the ADX library that F-Zero GX links ("ADXGCSDK Ver.05Sep2002Patch2", "Build May 9 2003") with
its own copy of CodeWarrior. In five ADX functions, retail code shows a back-end decision that no compiler we have
makes from plain C. We keep a small steering construct at each of those spots so that the rebuilt files stay
byte-identical, and we mark each one `MISSING CRI COMPILER BEHAVIOUR (not a device, docs/CRI_COMPILER.md)`.

**What retail shows.** In these decoders the loads of the stack-passed parameters come after the prologue's `stmw`,
or after a store through a pointer. MWCC's final scheduler puts them there only when the parameters' stack slots
count as escaped (their address used). The plain C body leaves the slots unescaped, so the loads move earlier.

**Why no plain C reproduces it.** From the CC0 compiler source (doldecomp/mweppc, `Alias.c`), and confirmed on real
GC/1.3.2 with nine variants: a stack slot becomes escaped only when its address reaches back-end PCode as a call
argument, a compare operand, or the input of arithmetic other than `add`/`addi`/`addis`. Any such use that stays live
appears in the output, and retail has no such instruction. A dead use survives to the back end only when the source
optimizer is told to keep it. The IR optimizer log (`tools/capture/irolog.py`) of the steered body and of the plain
body differs only in that copy. The decision is the back end's, not the source optimizer's. Every shipped compiler
we have was measured (GC 1.0 to 3.0a5.2, 2.0p2, about 190 option spellings); all of them give the stock order. See
docs/MWCC_IDIOMS.md, "When a stack-passed parameter counts as escaped".

**Why we think CRI's compiler differed.** The same `ADX_DecodeMono4` source matches the retail code of another game,
MK Deception, with an unmodified GC/2.7. F-Zero GX's copy of the same function needs the steering. So the source is
the same, and the compiler behaved differently.

**How it is counted.** By the owner's decision of 2026-12-19 (DECISIONS.md C76) these markers are **not** compiler-diff devices. They are
counted on their own (`cri_behaviour` in `tools/scope_metrics.py`), as lost code is (docs/LOST_CODE.md). A modelled
compiler with the missing behaviour added was measured and declined: it would be a guessed compiler, not a known
release. The steering is replaced by plain C if a CRI build of the compiler, or other evidence of the original form,
turns up.

## Where they are

| File | Markers | Functions |
|---|---:|---|
| `src/dol/adx/adx_dcd5.c` | 8 | ADX_DecodeSte4, ADX_DecodeSte4AsSte (parameter copies only), ADX_DecodeSte4AsMono (parameter copies only), ADX_DecodeMono4 |
| `src/dol/adx/adx_bwav.c` | 3 | ADX_DecodeInfoWav |
| `src/dol/adx/adx_bsps.c` | 2 | ADX_DecodeInfoSpsd |
| `src/rel/movie_module/dct_fsri.c` | 1 | DCT_FsriInitScanTbl (a unit compiler, not a steering construct; see below) |

adx_bwav's WAV_SWAP32 macro is a REVIEW NOTE, not a CRI marker (DECISIONS.md C78: CRI's own adx_bau.c has a SWAP32
macro). ADX_DecodeInfoSpsd used `#pragma scheduling 7450` until 2026-12-20 (round 13); that is not a library
setting (`-proc 7450` on every dol/adx and dol/ahx unit: 183 of 517 functions in 44 of 57 units differ), and the
documented form closes it: with the stack slots aliased by every store, the loads keep their source position ahead
of the store through data_offset, and EXP-d21a's patched compiler makes the plain body exact.

ADX_DecodeSte4AsSte and ADX_DecodeSte4AsMono also need more than the escape. The declined model compiler (EXP-d21a)
closes none of their compare rows: without the end compares AsMono is 278 rows off and AsSte 227, under stock GC/1.3.2
and the patched compiler alike (crit19 #111). In AsMono the compares keep the argument pointer live through the loop
(EXP-h19b), which is loop-wide interference, not the stack-slot escape; that steering is not explained yet. Owner
ruling C89 applies the test to both: their end compares (with the `opt_dead_assignments off` around each function)
are WARNING devices, and only their parameter copies keep this label.

**Not this behaviour, so marked as compiler-diff devices (`WARNING`, 2026-12-20, owner rule C77):** the label is
only for the escape described above, made with the documented form (a dead compare kept by `opt_dead_assignments
off`, and the parameter copies it needs). These are ordinary steering and carry WARNING markers instead:
- ADX_DecodeSte4AsMono: `#pragma opt_propagation off` and the split left prediction with the dead `zero` arm of the
  inner-loop clamp (both for the left clamp's colour order only), and the three dead address compares at the end of
  the function with the `opt_dead_assignments off` around it (one device, crit19 #111): the siblings' form, but
  278 rows off without them under EXP-d21a as under stock GC/1.3.2.
- ADX_DecodeSte4AsSte: the three dead address compares at the end of the function with the `opt_dead_assignments
  off` around it (one device, owner ruling C89; accepted as this behaviour under C76 until then): 227 rows off
  without them under EXP-d21a as under stock GC/1.3.2.
- Round 19 (EXP-h19a, commit f387c157a; crit19 #111): three AsMono devices removed, one re-spelled. Removed:
  `register short coefficient1`, `dead_sum` with the four dead asm writes, and `include/adx_compiler_diff.h` (the
  `ADX_COMPILER_DIFF_DEAD_WRITE` macro). Re-spelled, not removed: the entry-block dead address compares (owner
  ruling C86, crit17 #98) became the siblings' end-of-function compares against `num_samples`, which stay a WARNING
  device (above). With local cursors for the three pointers its loop advances (inferred, REVIEW NOTE) the entry
  block needs no other steering. That commit's subject ("4 devices") and its CRI label for the end compares were
  corrected afterwards.

## Sofdec: dct_fsri.c (owner ruling C83, 2026-12-20)

The same label covers one Sofdec unit with a different mechanism. CRI's Sofdec units in movie_module are built with
GC/2.0, the MW 2.4.7 line their version string names; dct_fsri.c is built with GC/2.5. Under GC/2.0 the loop of
DCT_FsriInitScanTbl stores `destination[i]` before it loads `source[i + 1]`; retail hoists the load, as GC/2.5 does.
The back-end log (`tools/capture/belog.py`) shows a `memory (may alias)` edge from that store to that load under
GC/2.0 once the const parameter pointer has been advanced by `addi` in the loop; GC/2.5 keeps the pointer distinct.
Retail's pointers are parameters, advanced by `addi`, and the only caller passes two stack arrays, so no GC/2.0 source
gives retail's order. Nothing is added to the C: the stand-in is the unit's compiler. It is replaced if a CRI build
of the compiler ("Patch3") turns up.

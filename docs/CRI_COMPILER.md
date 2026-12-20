# Missing CRI compiler behaviour (ADX decoders)

CRI Middleware built the ADX library that F-Zero GX links ("ADXGCSDK Ver.05Sep2002Patch2", "Build May 9 2003") with
its own copy of CodeWarrior. In six ADX functions, retail code shows a back-end decision that no compiler we have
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
| `src/dol/adx/adx_dcd5.c` | 15 | ADX_DecodeSte4, ADX_DecodeSte4AsSte, ADX_DecodeSte4AsMono, ADX_DecodeMono4 |
| `src/dol/adx/adx_bwav.c` | 4 | ADX_DecodeInfoWav (and the WAV_SWAP32 macro) |
| `src/dol/adx/adx_bsps.c` | 1 | ADX_DecodeInfoSpsd |
| `include/adx_compiler_diff.h` | 1 | the `ADX_COMPILER_DIFF_DEAD_WRITE` macro used by ADX_DecodeSte4AsMono |

ADX_DecodeSte4AsSte and ADX_DecodeSte4AsMono also need more than the escape. Even the declined model compiler leaves
each of them one instruction short, so their remaining steering is not explained yet.

adx_bsps.c's marker is not the escape described above. Its `#pragma scheduling 7450` makes the final scheduler load
the third stack argument of ADX_DecodeInfoSpsd *before* the `slwi` and the store through data_offset, as retail does;
an escaped slot would force the load *after* such a store. The pragma changes the scheduler's machine model, not alias
sets. It is listed here because it is a CRI decoder with the same kind of unexplained back-end difference, not
because the escape explains it; its cause is unknown (see the note in adx_bsps.c).

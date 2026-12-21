#ifndef ADX_COMPILER_DIFF_H
#define ADX_COMPILER_DIFF_H

/* WARNING: compiler-diff device, not original code: asm-only steering (docs/ASM_POLICY.md: the worst kind).
 *
 * The entry-block instruction order and register colouring of the ADX decoders are not reproduced by any
 * shipped compiler or flag set we measured (cause unknown). They are reproduced here by dead register
 * writes: `mr r6, value` emits nothing, because r6
 * (the fourth argument register) is copied into its own register object when the function is entered, so a
 * later write to r6 is dead and MWCC deletes it before register colouring. Until then the write exists,
 * and it has an effect that survives it: `value` has a reader in the entry block, so the first instruction
 * scheduling issues the instruction that defines `value` earlier (it is no longer a leaf of the dependency graph).
 *
 * (Until round 17 the macro also made the addresses of the three stack-passed parameters escape; those three
 * writes were replaced by dead address compares, still a device (marked in ADX_DecodeSte4AsMono).)
 *
 * `value` must be a `register` variable or parameter. This is a macro, not an inline function, because an
 * inline function's parameter would be a register object of its own. The technique (not code) is the dead
 * `mr r6` consumers of the RE4 decomp's ADX_DecodeSte4AsMono (adonis-singh/re4, src/lib/adx_dcd5.c); that
 * project is not one of the permitted evidence sources, so nothing here counts as evidence of the original.
 * Only ADX_DecodeSte4AsMono uses it, for the four entry-block writes. Measured 2026-12-20 (GC/1.3.2): replacing
 * its seven writes with C dead copies, compares or differences, with or without `opt_dead_assignments off`, is 192 to
 * 297 rows off. Round 17: with the three address writes replaced by dead compares (and `opt_dead_assignments off`
 * around the function) the body is exact; the remaining four writes replaced by C dead copies, compares against
 * `state`, 0, `num_samples` or themselves, or a sum are 242 to 250 rows off, and any one of them dropped 4 to 18. */
#ifdef __MWERKS__

#define ADX_COMPILER_DIFF_DEAD_WRITE(value) asm { mr r6, value }

#else

/* Other compilers (ports): the same operation in plain C. */
#define ADX_COMPILER_DIFF_DEAD_WRITE(value) ((void)0)

#endif

#endif

#ifndef GAME_FLAG_BIT_H
#define GAME_FLAG_BIT_H

#include "ppc_intrinsics.h"

/* Bit n of a flag word, as 0 or 1. Bit 0 is the least significant bit. An original macro (owner, 2026-12-13).
 *
 * F-Zero AX (disc GFZJ8P Rev C) shows the one-bit test. Its debug modules are barely optimized, and they test pads
 * and state flags with a one-bit rlwinm, next to plain masks in the same files: fzD.sel.rel about 200 times, and in
 * fzD.title.rel the function at 90015c84, the counterpart of fn_4_D420. They compare the bit as signed, for words as
 * well, as __rlwinm does in a probe at -O0; `(x >> n) & 1` of an unsigned word compares as unsigned there.
 *
 * REVIEW NOTE: the macro's name and its text are ours. No retail string or symbol names it, and Super Monkey Ball,
 * from the same studio and engine but an older compiler, uses plain masks.
 *
 * GX needs the intrinsic, not only the same bit:
 * - Retail reads the bit with a one-bit rlwinm (lwz or lhz, then rlwinm rD, rS, 32 - n, 31, 31). A plain
 *   `(x >> n) & 1` becomes a mask test once two or more tests of the same variable share the value.
 * - After the test, retail loads other globals again. GC/1.3.2 treats the intrinsic like a call, so it
 *   keeps no global in a register across it; with a plain shift it does.
 * - One spelling matches whole files: every one-bit test in main_rel/coli.c, all pad tests (PAD_BIT,
 *   game/pad.h) and the state flags in the three name_entry.c files. There, a signed cast instead leaves 145 to
 *   512 differing rows.
 * Most flag words in retail use a plain `flags & MASK`. Use this macro only where retail has the
 * one-bit rlwinm. It tests a bit; FLAG_CLEAR below clears one. */
#define FLAG_BIT(word, n) PPC_RLWINM((word), (32 - (n)) & 31, 31, 31)

/* The same one-bit test with a variable bit number, through MWCC's __rlwnm: no C form emits retail's rlwnm
 * (measured; owner 2026-12-04). The code numbers bits two ways, and both appear beside `31 - j` shifts:
 * BIT_TEST(word, n) tests bit 1 << n, BIT_TEST_MSB(word, n) tests bit 0x80000000 >> n. */
#define BIT_TEST(word, n) PPC_RLWNM((word), (32 - (n)) & 31, 31, 31)
#define BIT_TEST_MSB(word, n) PPC_RLWNM((word), ((n) + 1) & 31, 31, 31)

/* Clears bit n of a flag word. It has two uses, under different rulings:
 * - The three name_entry.c files (sel, option, title): every single-bit clear of the file goes through it, accepted
 *   by owner ruling C87 (AX shows the bit-30 reload at all three of its copies; the macro text is ours). Each file
 *   carries a REVIEW NOTE. Not a device there.
 * - main_rel/coli.c fn_1_1D0CC: one site, a device, marked below and at the site.
 *
 * WARNING: compiler-diff device, not original code (the coli.c use only): in coli.c plain `word &= ~MASK` is the
 * form ruled original (C52, an owner ruling, not a measurement) and matches at every other clear (the other coli.c
 * clears were plain-tested and use it). The macro is kept in coli.c only where the plain form does not match:
 * - main_rel/coli.c fn_1_1D0CC `if (inside) FLAG_CLEAR(mask, 29)`: the intrinsic's argument receives the propagated
 *   literal and is not folded (retail `lis r0,0x2000; rlwinm`); 537 lines with `&=` (every register renumbered),
 *   275 diff lines with any folded form, which is one instruction (`li` for retail's `lis; rlwinm`) plus branch
 *   offsets (C88).
 * History of the name_entry.c use (a WARNING device at the bit-30 clear until C87; kept as the evidence record):
 * - sel/name_entry.c fn_10_25888, option/name_entry.c fn_4_D420, title/name_entry.c fn_8_FC5C, the clear of bit 30:
 *   the compiler treats the intrinsic like a call, so the global pointer is loaded again for the store, as retail
 *   does; `&= ~0x40000000` keeps it in a register (55 lines). Tried without a match: `x = x & ~M`, reversed operands,
 *   casts, `^=`, a constant mask, `p[0].f =`/`(*p).f =` targets, an inline helper and a bit-field view (byte access).
 *   Also a volatile-qualified access to the field (55 lines). Why no plain form can work: the read reuses the pointer
 *   loaded in the loop condition, so the reuse is the IR's global common-subexpression pass; that pass drops an
 *   available load only at an assignment to its variable, an indirect store, an asm statement or a function call
 *   (IRO_GetExprKills, IroCSE.c), and the IR log shows __rlwinm as a Funccall node. Of these only a call-like node
 *   emits no code of its own. The back end's local load reuse cannot merge the two loads, which sit in different blocks.
 * F-Zero AX's optimized modules (fz.title.rel 9000e7c4, fz.sel.rel 9002867c) reload the pointer the same way, which
 * fits an intrinsic but does not prove it; SMB1 (same studio, older compiler) clears with plain `&= ~` throughout.
 * In the same function of both games the bit-29 and bit-28 clears after sound_se_play load the pointer once for read
 * and store, but that does not show their spelling: FLAG_CLEAR there gives the same bytes as `&= ~` (round 18, title
 * fn_8_FC5C, each and both: 0 differing lines beyond the base's relocation names). After the call no earlier load of the
 * pointer is available, so read and store load it in one block, where the back end merges the loads. Only the bit-30
 * clear follows a block (the loop condition) whose load of the pointer is still available. AX's debug fzD.title.rel
 * (90015c84) has no call there, while it calls the letter and default-name helpers that the optimized builds inline,
 * so the site is no inline function. The IR leaves three ways to keep the store's pointer load apart from the read's:
 * a kill between them (a call node), a volatile-qualified load of the pointer, or a different pointer object. Only
 * the first emits retail's code without a view cast. Also measured (2026-12-20): the letter loop as an inline helper
 * shared with name_entry_set_default_name (295 lines; the loop takes the second loop's shape, so retail's first loop
 * is not inside an inline function); a u32 bit-field view (byte access, 56).
 * Round 17 (2026-12-20): the whole redraw (colour, letter loop and the clear) as one inline helper (295), the same
 * helper with the plain clear left at the site (295), and a helper that takes a pointer to the flags (174): none keeps
 * the store's pointer load apart from the read's. These results suggest (an inference, not verified) that the retail
 * loop body is the inlined name_entry_add_letter, so that the letter loop is open-coded there and the clear is no part
 * of an inline.
 * coli.c: an inline helper clearing through a pointer, shared with the later `found &= ~0x20000000` clear (537), a
 * value helper at both clears (275), `*(&mask) &=`, a local pointer to mask (537). Round 17: s32 and u8 mask (537, 284), the
 * initial value as a declaration initializer (537), `mask &= ~mask` (275), a conditional expression (342). With mask
 * declared first the plain form leaves 289 lines: mask and the `circle` flag swap r14/r21 and the clear stays a
 * `rlwinm mask,mask` instead of retail's `lis r0,0x2000; rlwinm mask,r0`, the propagated-but-unfolded operand again.
 * AX's counterpart (main.dol 80024674) keeps a 0/1 flag there (`li r21,0` under `inside`), so AX shows nothing about
 * the GX clear; main.dol 800263bc, cited before, is fn_1_1C0D0's counterpart (C88).
 * Against one shared clear macro (measured 2026-12-20, every single-bit clear of 18 files rewritten with it): 12
 * functions in 8 files need the plain form, among them sel.c fn_10_3A98 (bit 30 of a flag word in the same sel module,
 * 10 lines with the macro), winning.c fn_15_1F4 (15), coli_b.c fn_1_287E8 (15), game.c, interview.c, emblem.c, memcard.c.
 * Round 18 (2026-12-20):
 * - IR log (irolog, GC_2_5, title fn_8_FC5C): with `x = x & ~0x40000000` the common-subexpression pass replaces both
 *   the read's and the store's load of lbl_8_bss_550 with the loop condition's load; with the intrinsic it replaces only
 *   the read's. CheckCommonSub (IroCSE.c) takes the first available match in function order that is not itself
 *   replaced, and the loop condition's load is available at the loop exit, so every plain spelling of the store gets
 *   it. GetExprKillsByFunctionCall makes no exception for intrinsics.
 * - Census of every retail object (GX) and every optimized AX module (fz.*.rel, main.dol): a one-word clear that reads
 *   through one pointer load and stores through a load of the pointer made after the read occurs only at this
 *   name_entry bit-30 clear: GX sel, option and title, AX fz.sel.rel 9002867c, fz.title.rel 9000e7c4 and
 *   fz.test.rel 9000d484 (one source compiled six times). A literal loaded into a scratch register and rotated by an
 *   rlwinm in the same block occurs in GX game code only at the coli.c clear; the other li/lis + rlwinm pairs found
 *   are variables assigned just before the instruction: GX coli.c tests, __CARDAllocBlock and GXSetPixelFmt; AX
 *   main.dol five pairs, three in callee-saved registers and two with the shapes of those two GX SDK pairs. The
 *   coli.c tests compile the same as a plain `(x >> n) & 1` (each of fn_1_1D0CC's five tests and the first of
 *   fn_1_19AE0's: 0 lines). In fn_1_1D0CC itself the accepted coli_bit (__rlwnm) keeps the inlined `side` literals
 *   unfolded as shift amounts (`li r3,3; rlwnm.` and `li r3,30; rlwnm.`): the same propagation into an intrinsic's
 *   argument, through a macro that is accepted, in the same function.
 * - Not removed in round 18 (the name_entry.c use was accepted afterwards under C87). Neither shape has a second
 *   source site in either game. Declarations outside the body cannot split the two loads (read from the source, not
 *   measured): IRO_ExprsSame compares node kind, result type and object, and every access to the global is spelled
 *   alike, so another pointer type, an array or struct form of the global or a redeclaration changes all its loads
 *   together, and an alias would be a second symbol, which retail's relocations rule out. Only a kill between the
 *   read and the store's address splits them. */
#define FLAG_CLEAR(word, n) ((word) = PPC_RLWINM((word), 0, (32 - (n)) & 31, (30 - (n)) & 31))

#endif

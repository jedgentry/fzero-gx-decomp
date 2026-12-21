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

/* Clears bit n of a flag word.
 *
 * WARNING: compiler-diff device, not original code: plain `word &= ~MASK` is the original form and matches at every
 * other clear (19 sites in coli.c and the three name_entry.c files were plain-tested and use it). This macro is
 * kept only at the four sites where the plain form does not match, each marked at the site:
 * - main_rel/coli.c fn_1_1D0CC `if (inside) FLAG_CLEAR(mask, 29)`: the intrinsic's argument receives the propagated
 *   literal and is not folded (retail `lis r0,0x2000; rlwinm`); 537 lines with `&=`, 275 with any folded form.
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
 * In the same function of both games the bit-29 and bit-28 clears after sound_se_play are plain (one pointer load for
 * read and store), so the original spelled the bit-30 clear differently at that one site. AX's debug fzD.title.rel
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
 * `rlwinm mask,mask` instead of retail's `lis r0,0x2000; rlwinm mask,r0`, the propagated-but-unfolded operand again. AX's word at that site is another
 * object (starts at 0xE0000000, three bits cleared, its address passed to 80027e90), so AX shows no GX-like shape.
 * Against one shared clear macro (measured 2026-12-20, every single-bit clear of 18 files rewritten with it): 12
 * functions in 8 files need the plain form, among them sel.c fn_10_3A98 (bit 30 of a flag word in the same sel module,
 * 10 lines with the macro), winning.c fn_15_1F4 (15), coli_b.c fn_1_287E8 (15), game.c, interview.c, emblem.c, memcard.c. */
#define FLAG_CLEAR(word, n) ((word) = PPC_RLWINM((word), 0, (32 - (n)) & 31, (30 - (n)) & 31))

#endif

#include "types.h"

extern int lbl_8017B028;
const int lbl_800911E0[16] __attribute__((aligned(32))) = {
    0, 1, 2, 3, 4, 5, 6, 7, -8, -7, -6, -5, -4, -3, -2, -1
};

#define CLAMP_SAMPLE(x)                 \
    if (x > 32767 || x < -32768) {  \
        if (x < -32768) {             \
            x = -32768;               \
        } else if (x > 32767) {       \
            x = 32767;                \
        }                               \
    }

/* Two-tap history prediction, converted from the coefficients' twelve fractional bits. */
static inline int PredictSample(int c0, int c1, int high, int previous) {
    int value = c0 * high;
    value += c1 * previous;
    return value >> 12;
}

int ADX_DecodeSte4AsSte(const signed char *input, int num_samples, short *output_left,
                short delay_left[2], short *output_right, short delay_right[2],
                short coefficient0, short coefficient1, short *random_state,
                short random_multiplier, short random_increment);
int ADX_DecodeSte4AsMono(const signed char *input, int num_samples, short *output_left,
                short delay_left[2], short *output_right, short delay_right[2],
                short coefficient0, short coefficient1, short *random_state,
                short random_multiplier, short random_increment);

/* MISSING CRI COMPILER BEHAVIOUR (not a device, docs/CRI_COMPILER.md): keeps the dead address compares at the end of
 * ADX_DecodeSte4 alive until register allocation (see there). The body is exact with the pragma on; whether it has
 * other dead assignments that the pragma also keeps was not checked. */
#pragma opt_dead_assignments off
int ADX_DecodeSte4(const signed char *input, int num_samples, short *output_l, short delay_l[2],
                short *output_r, short delay_r[2], short coefficient0, short coefficient1,
                short *random_state, short random_multiplier, short random_increment) {
    int result;
    int escaped;
    short increment;
    short multiplier;
    short *state;

    /* MISSING CRI COMPILER BEHAVIOUR (not a device, docs/CRI_COMPILER.md): the three stack-passed parameters are copied
     * into locals (declared in this order) because the address compares below make the parameters
     * themselves address-taken; the copies keep the three loads in the entry block with retail's
     * registers. The honest form passes random_state, random_multiplier and random_increment directly. */
    state = random_state;
    multiplier = random_multiplier;
    increment = random_increment;
    if (lbl_8017B028 == 0) {
        result = ADX_DecodeSte4AsSte(input, num_samples, output_l, delay_l, output_r, delay_r,
                             coefficient0, coefficient1, state, multiplier, increment);
    } else {
        result = ADX_DecodeSte4AsMono(input, num_samples, output_l, delay_l, output_r, delay_r,
                             coefficient0, coefficient1, state, multiplier, increment);
    }
    /* MISSING CRI COMPILER BEHAVIOUR (not a device, docs/CRI_COMPILER.md): dead compares of the three stack-parameter
     * addresses, kept by `#pragma opt_dead_assignments off` and deleted after register allocation, so
     * nothing of them reaches the object code. A compare of a parameter's address makes MWCC count that
     * stack slot as escaped (worst-case alias), so the final scheduler orders the parameter loads after
     * the prologue's `stw r31`, as retail does. Natural form (parameters passed on, plain if/else or
     * returns, MK Deception's early return): 6 lines off. No shipped compiler or flag set changes it (GC/1.0 to 2.7
     * and 1.3.2r, and the settings the CC0/MIT decomps use for their CRI ADX files: Shadow, Heroes, SA2B, MK
     * Deception; measured 2026-12-14). Cause unknown. Round 5: retail loads the three values in memory order
     * (`lwz r31,40(r1)` first); a conditional expression, early returns, the branches swapped (12 rows) and
     * local copies in any order all stay at 6 or 12 rows. */
    escaped = (int)&random_state == result;
    escaped = (int)&random_multiplier == result;
    escaped = (int)&random_increment == result;
    return result;
}
#pragma opt_dead_assignments reset

/* Part of the device marked at the end compares of ADX_DecodeSte4AsSte (owner ruling C89): keeps those dead
 * compares alive until register allocation. */
#pragma opt_dead_assignments off
int ADX_DecodeSte4AsSte(const signed char *input, int num_samples, short *output_left,
                short delay_left[2], short *output_right, short delay_right[2],
                short coefficient0, short coefficient1, short *random_state,
                short random_multiplier, short random_increment) {
    int multiplier;
    short *state;
    short increment;
    int c0;
    int c1;
    int older_left;
    int older_right;
    int previous_right;
    int previous_left;
    int block;
    int packed_left;
    int packed_right;
    short gain_left;
    short gain_right;
    int i;
    int escaped;

    /* MISSING CRI COMPILER BEHAVIOUR (not a device, docs/CRI_COMPILER.md): the three stack-passed parameters are copied into
     * locals because the address compares below make the parameters themselves address-taken; the copies
     * keep the three loads in the entry block. The honest form uses random_state, random_multiplier and
     * random_increment directly. */
    state = random_state;
    c1 = coefficient1;
    c0 = coefficient0;
    multiplier = random_multiplier;
    increment = random_increment;
    previous_left = delay_left[0];
    older_left = delay_left[1];
    previous_right = delay_right[0];
    older_right = delay_right[1];
    for (block = 0; block < num_samples / 2; block++) {
        short code;

        code = *(const short *)input;
        if (code & 0x8000) return block * 2;
        gain_left = ((code ^ *state) & 0x1fff) + 1;
        *state = increment + *state * multiplier;
        *state &= 0x7fff;
        code = *(const short *)(input + 18);
        if (code & 0x8000) return block * 2;
        gain_right = ((code ^ *state) & 0x1fff) + 1;
        *state = increment + *state * multiplier;
        *state &= 0x7fff;
        input += 2;
        for (i = 0; i < 16; i++) {
            int decoded_right;
            int low_left;
            int low_right;

            packed_left = input[0];
            packed_right = input[18];
            input++;
            older_left = (packed_left >> 4) * gain_left +
                ((c0 * previous_left + c1 * older_left) >> 12);
            CLAMP_SAMPLE(older_left);
            decoded_right = (packed_right >> 4) * gain_right;
            decoded_right += (c0 * previous_right + c1 * older_right) >> 12;
            CLAMP_SAMPLE(decoded_right);
            output_left[0] = older_left;
            low_left = lbl_800911E0[packed_left & 15];
            output_right[0] = decoded_right;
            low_right = lbl_800911E0[packed_right & 15];
            previous_left = low_left * gain_left +
                PredictSample(c0, c1, older_left, previous_left);
            CLAMP_SAMPLE(previous_left);
            previous_right = low_right * gain_right +
                PredictSample(c0, c1, decoded_right, previous_right);
            CLAMP_SAMPLE(previous_right);
            output_left[1] = previous_left;
            older_right = decoded_right;
            output_left += 2;
            output_right[1] = previous_right;
            output_right += 2;
        }
        input += 18;
    }
    /* WARNING: compiler-diff device, not original code: dead compares of the three stack-parameter addresses, kept
     * by the `#pragma opt_dead_assignments off` around this function (compares and pragma are one device) and
     * deleted after register allocation, so nothing of them reaches the object code. Owner ruling C89 (crit19
     * #111): they carried the CRI-behaviour label under C76, but patched GC/1.3.2 with stack parameters escaped
     * from entry (EXP-d21a) closes none of their rows (227 without them, as under stock GC/1.3.2), so they do more
     * than the escape of docs/CRI_COMPILER.md, as ADX_DecodeSte4AsMono's identical compares do. The honest form has
     * no compares and no pragma. Earlier notes follow. They make MWCC treat the parameter slots as escaped, so the final
     * scheduler orders the three parameter loads after the prologue's stmw, as retail does. Without the
     * device the function is 227 lines off, because the colouring of the whole function changes: retail
     * leaves every parameter in a caller-saved register (r3-r10 in place, `extsh r10,r10`, and the three stack
     * values in r12, r11, r0) and puts the loop temporaries in r20-r26, so it saves r19..r31; the natural
     * body copies the coefficients to callee-saved registers (`extsh r30,r9`) and needs r18 too. Using
     * coefficient0/1 directly, declaration orders of the copies, `register`, and the compilers and flags
     * of the notes above do not change this. Cause unknown.
     * Round 5 (real GC/1.3.2, scratch compiles): all three compares are needed (any one or two: 178 to 196
     * rows); the compared value does not matter (`== block` is exact, `== 0` is 6 rows) but taking the
     * addresses without a compare is 233; with the compares the copies are needed too (parameters used
     * directly: 216) and their types are exact only as declared (`int multiplier; short increment; int c0; int c1`;
     * other type choices 12 to 106 rows). Without the device, statement order of the inner loop changes the
     * colouring but never closes it: 24,000 random topological orders and a hill climb over order, local
     * declaration order and a `num_blocks` local reach 170 rows at best (that body keeps r9/r10 in place, as
     * retail does, but gives the loop bound r12 and the increment a callee-saved register, where retail keeps
     * state, multiplier and increment in r12, r11, r0 and the bound in r19). Retail's three stack values
     * behave as high-numbered webs loaded straight from their stack slots, which is what the address compares
     * produce; no ordinary source form was found that does. */
    escaped = (int)&random_state == num_samples;
    escaped = (int)&random_multiplier == num_samples;
    escaped = (int)&random_increment == num_samples;
    delay_left[0] = previous_left;
    delay_left[1] = older_left;
    delay_right[0] = previous_right;
    delay_right[1] = older_right;
    return num_samples;
}
#pragma opt_dead_assignments reset

/* WARNING: compiler-diff device, not original code: (ordinary steering, outside the escape law of docs/CRI_COMPILER.md) keeps the dead arm in ADX_DecodeSte4AsMono's inner loop and the
 * copies of its stack-passed parameters alive until register allocation (see there). Measured (round 4, one device
 * removed from this body at a time): without this pragma the function is 313 rows off, whatever else is natural;
 * with it, and with the dead arm replaced by the plain prediction, 6 rows. The pragma is what keeps the coefficient
 * copies c0 and c1 in the argument registers r9 and r10; using coefficient0 and coefficient1 directly under it is
 * 116 rows off. Tried: rounds 3-12 (EXP-t1, u1, a28a, d8): every source order, the escape family of the other
 * decoders alone (9 rows at best), C dead copies in place of the asm writes under this pragma (192-297 rows).
 * Round 13 (E3): the escape family alone (copies, compares, opt_dead_assignments off) with the gain update and the
 * sample decode/mix as inline helpers (their locals then number as temporaries): 129 to 319 rows.
 * Round 13 (G4): MK Deception (CC0) has no C for this function to compare: it builds ADX_DecodeSte4AsMono and
 * ADX_DecodeSte4AsSte from retail assembly sequences (only Ste4 and Mono4 are C there). With every other device
 * kept, the dead arm replaced by one inline sample step (nibble * gain plus the prediction, clamped; with or
 * without product/sum/shifted locals) is 45 rows off for the low left sample, 62 for both low samples or all
 * four; through PredictSample 143 to 168. MK Deception's ADX_DecodeMono4 history update (the high sample kept in
 * its own local and copied to the history at the end of the iteration) for the left channel: 101 to 233. The
 * plain statement form stays the closest (6 rows).
 * Round 14 (H1): the whole file built with `-opt nopropagation` in place of this pragma keeps AsMono, Ste4 and
 * Mono4 exact but puts ADX_DecodeSte4AsSte 30 rows off, so it is not a file setting. The natural body with the
 * escape family is 303 rows under GC/1.3, 1.3.2 and 1.3.2r, 313 under 2.0-2.7, 353 under 1.2.5/1.2.5n, also with
 * SA2B's (CC0) CRI flags `-opt peep -opt schedule -fp_contract on`. MK Deception builds all four decoders as one
 * archive member (adx_dcd5.o), so there is no separate TU; no second retail copy of this function is available.
 * Round 18 (x18g, real GC/1.3.2, GFZE01): on the natural body the pragma's effect has a natural cause. Its capture
 * with and without the pragma differs only in `increment` and `low_left`, and the IR optimizer log shows three
 * propagations: `(int)increment` hoisted out of the outer loop with the copy from random_increment propagated into
 * it, low_left forward-substituted, and the copy `older_right = decoded_right` propagated into the low right
 * prediction. `int increment` and the first mix written back into decoded_right (dead after that copy) give, with
 * propagation on, the same object as the pragma: the body with the escape family (the C76 construct: parameter
 * copies, end compares, opt_dead_assignments off; natural apart from that) 20 rows (also on the patched
 * EXP-d21a compiler); with the delay loads in the order previous_left, previous_right, older_left, older_right, 16
 * (the two `lis` registers swapped, older_left's load one place late, and the left-clamp rows described at the dead
 * arm below). All 720 orders of the six entry statements on that body: 16 at best. In the current body the pragma
 * cannot go on its own: without it, with those two changes, the function is 6 rows off (the left clamp), because
 * propagation folds the dead `zero` arm.
 * Round 19 (EXP-h19a): with local cursors for the three advanced pointers (REVIEW NOTE in the function) the entry
 * block needs no steering and the escape is the siblings' form, so this pragma's only job left is the dead arm of
 * the left prediction: without it this body is 303 rows off. The natural body (no pragma, the honest prediction,
 * cursors, the siblings' escape form, the first mix written back into decoded_right) is 6 rows off in all three
 * regions, exactly the left clamp described there (303 with that mix in `mixed`). */
#pragma opt_propagation off
/* Part of the device marked at the end compares of ADX_DecodeSte4AsMono (crit19 #111, owner ruling C89): keeps
 * those dead compares alive until register allocation. */
#pragma opt_dead_assignments off
int ADX_DecodeSte4AsMono(const signed char *input, int num_samples, short *output_left,
                short delay_left[2], short *output_right, short delay_right[2],
                short coefficient0, short coefficient1, short *random_state,
                short random_multiplier, short random_increment) {
    /* REVIEW NOTE: inferred. The three pointers the loop advances are local cursors. The only evidence is the
     * entry block's schedule and colours: retail keeps input, output_left and output_right in r3, r5 and r7, walks
     * them in place and shows no copy instruction. With the cursors the entry block is retail's (each cursor copy
     * keeps its parameter's entry move alive into the first scheduling, so the loads issue one cycle later and the
     * `srawi` of num_samples / 2 lands before older_left's load; their extra webs also colour the two `lis` as
     * retail does). They work all or nothing: the parameters used directly, or any two of the three cursors, give
     * 14 rows off, all in the entry block. In ADX_DecodeSte4AsSte and ADX_DecodeMono4 cursors and the parameters
     * compile to the same code. MK Deception's (CC0) ADX_DecodeMono4 advances its parameters; SA2B's (CC0)
     * reconstruction uses a local input cursor only, in its two stereo decoders. Measured round 19 (EXP-h19a,
     * crit19 #111). */
    const signed char *src = input;
    short *dst_left = output_left;
    short *dst_right = output_right;
    int multiplier;
    short *state;
    short increment;
    int c0;
    int c1;
    int older_left;
    int older_right;
    int previous_right;
    int previous_left;
    int block;
    int packed_left;
    int packed_right;
    short gain_left;
    short gain_right;
    int i;
    int num_blocks;
    int escaped;

    num_blocks = num_samples / 2;
    /* MISSING CRI COMPILER BEHAVIOUR (not a device, docs/CRI_COMPILER.md): the three stack-passed parameters are copied into
     * locals because the dead address compares below make the parameters themselves address-taken; the copies keep
     * the three loads in the entry block. The honest form uses random_state, random_multiplier and
     * random_increment directly. */
    state = random_state;
    c1 = coefficient1;
    c0 = coefficient0;
    multiplier = random_multiplier;
    increment = random_increment;
    previous_left = delay_left[0];
    older_left = delay_left[1];
    previous_right = delay_right[0];
    older_right = delay_right[1];
    for (block = 0; block < num_blocks; block++) {
        short code;

        code = *(const short *)src;
        if (code & 0x8000) return block * 2;
        gain_left = ((code ^ *state) & 0x1fff) + 1;
        *state = increment + *state * multiplier;
        *state &= 0x7fff;
        code = *(const short *)(src + 18);
        if (code & 0x8000) return block * 2;
        gain_right = ((code ^ *state) & 0x1fff) + 1;
        *state = increment + *state * multiplier;
        *state &= 0x7fff;
        src += 2;
        for (i = 0; i < 16; i++) {
            int decoded_right;
            int low_left;
            int low_right;
            int mixed;
            int product;
            int sum;
            int shifted;
            int zero;

            packed_left = src[0];
            packed_right = src[18];
            src++;
            older_left = (packed_left >> 4) * gain_left +
                ((c0 * previous_left + c1 * older_left) >> 12);
            CLAMP_SAMPLE(older_left);
            decoded_right = (packed_right >> 4) * gain_right +
                ((c0 * previous_right + c1 * older_right) >> 12);
            CLAMP_SAMPLE(decoded_right);
            older_right = decoded_right;
            mixed = (older_left + decoded_right) * 7 / 10;
            CLAMP_SAMPLE(mixed);
            dst_right[0] = mixed;
            dst_left[0] = mixed;
            low_left = lbl_800911E0[packed_left & 15];
            low_right = lbl_800911E0[packed_right & 15];
            /* WARNING: compiler-diff device, not original code: the left prediction is split into the locals
             * product/sum/shifted, and the clamp carries a dead arm (`zero` is always 0) that redefines
             * older_right and older_left. With `#pragma opt_propagation off` the arm survives to register
             * allocation and is folded afterwards, so it emits nothing; it only lengthens shifted's and sum's
             * live ranges, which gives retail's colour order in the inner loop. Technique (not code) taken
             * from the RE4 decomp's ADX_DecodeSte4AsMono (adonis-singh/re4, src/lib/adx_dcd5.c). The honest
             * form is `previous_left = low_left * gain_left + ((coefficient0 * older_left + coefficient1 *
             * previous_left) >> 12); CLAMP_SAMPLE(previous_left);`. With the honest form (pragma and the other
             * devices kept) the body is 6 rows off: retail computes `low_left * gain_left` into r27 and the
             * shifted sum into r20, the honest form reuses r20 and r26. No split of the prediction (nine statement
             * orders of product, sum and shifted), inlined or late table loads, `PredictSample` for any of the
             * four predictions (6 to 276 rows, never below 6), a `ClampSample` inline (311) or one
             * `sum`/`shifted` temporary used by every prediction closes those rows. Round 5: neither does the order
     * of the statements of the whole inner loop (every single move and swap of the honest body, and every
     * second move from the nine best of those: none below 6; 4,500 random topological orders: best 72), nor
     * computing the right channel before the left (62 rows for the decode step, 331 for both channels).
     * Round 17 (belog, GC/2.6, which reproduces these 6 rows): they are the colour order of two webs. In the honest
     * body `shifted` (the srawi) has interference degree 27, below the 28 allocatable registers, and is pushed in
     * the first simplify sweep; `product` has degree 28 and is pushed in the second, so product is coloured first
     * (r20) and shifted second (r26). Retail has shifted r20, product r27, so shifted needs one more interfering web
     * at the srawi. The dead arm gives it several (sum, zero, ...: degree 31). Swapping the operands of the
     * addition, of the sum or of the product: 6, 44, 44, 6 rows. Dead copies of sum/shifted in place of the arm
     * (kept by opt_dead_assignments off): 6 rows, because a dead store into an unread variable is gone before
     * colouring; only stores into older_left/older_right keep the webs alive.
     * Round 18 (x18g, capture of the 16-row natural body named at the pragma above, and a replay of its colouring
     * graph that reproduces the capture exactly): `shifted` (degree 28) is pushed in the first simplify sweep and
     * `product` (29) later, so product is coloured first and takes low_left's r20. Removing one neighbour common to
     * both gives retail's two colours and changes nothing else; adding one to shifted alone does not. One of those
     * common neighbours is the argument pointer that the escape family's compares at the end of the function read
     * after the loop: it is coalesced into r1 and live through the whole loop at colouring time (85 of 132 webs carry
     * its edges; 9 with the compares in the entry block), and it is deleted with the compares. Moving the escape
     * into the entry block does not help: compares against num_samples, (int)state, random_state, num_blocks or
     * multiplier, `(void)&`, a stored address, stock or EXP-d21a, are 274 to 280 rows off. The left prediction on that
     * body through AsSte's PredictSample helper (low left, both lows, all four): 194 to 280 rows; three operand orders
     * of the prediction: 16, 54 and 16 rows.
     * Round 19 (EXP-h19a, GC/1.3.2 capture of the natural body with the cursors, replayed exactly with 29 colours):
     * product (degree 29) is pushed in the second sweep, after shifted (28), so it is coloured first and takes
     * low_left's r20. Removing one neighbour common to both (the argument pointer the end compares keep live, so r1,
     * num_samples, block, previous_right, older_right or a cursor) gives retail's two colours and changes nothing
     * else; from product alone: r1, block, previous_right or older_right. No natural form found on that body:
     * store and pointer-step orders, older_right computed directly, table reads inlined (32 forms: 6 to 107 rows),
     * the low sample scaled at its load (44, 280), operands swapped (6), a split with a temporary (51, 53), low_left
     * as the accumulator (83, 110), a `predicted` local (6), older_right = decoded_right moved later (66 to 303).
     * Round 19 (EXP-h19b, a port of the simplify/select/spill code of the CC0 mweppc Coloring.c that reproduces that
     * capture's push order and every colour): no local change and no single loop-wide change gives retail's order
     * (no form that keeps this body's long-lived webs, simulated; combinations of loop-wide changes were not
     * explored, crit19 #112). Retail's colours force the order sum, product, shifted, add before allocation (product shares r27 with c0 * older_left, which dies at the
     * sum; shifted shares r20 with low_left, which dies at the product), so shifted's range lies inside product's
     * and every web that interferes with shifted also interferes with product. Shifted cannot gain a neighbour of
     * its own; the order changes only if both lose one, and no numbering of the window's webs helps (5,040 orders
     * simulated, none). Retail's code has the same 21 long-lived webs live there as this body (the other
     * allocatable registers hold window temporaries; r14-r17 are unused), so the missing neighbour can only be one
     * of the six bookkeeping entries: r1, the argument pointer kept live by the end compares, or the second count of
     * a parameter web coalesced into its register (src, num_samples, dst_left, dst_right). Each of those spans the
     * whole loop, and one more or one fewer over the whole loop moves about 70 other colours (simulated: argument
     * pointer 70, num_samples' copy 70, a delay-pointer copy 72). Under EXP-d21a's patched compiler the natural body
     * is the same 6 rows (309 without the end compares). On this body, operand orders of the product, the sum and
     * either prediction, and table reads inlined or swapped: 6 to 50 rows. */
            product = low_left * gain_left;
            sum = c0 * older_left + c1 * previous_left;
            shifted = sum >> 12;
            previous_left = product + shifted;
            if (previous_left > 32767 || previous_left < -32768) {
                if (previous_left < -32768) {
                    previous_left = -32768;
                } else if (previous_left > 32767) {
                    previous_left = 32767;
                }
                zero = 0;
                if (zero != 0) {
                    older_right = shifted + 1;
                    older_left = sum;
                }
            }

            previous_right = low_right * gain_right +
                ((c0 * older_right + c1 * previous_right) >> 12);
            CLAMP_SAMPLE(previous_right);
            mixed = (previous_left + previous_right) * 7 / 10;
            CLAMP_SAMPLE(mixed);
            dst_right[1] = mixed;
            dst_left[1] = mixed;
            dst_left += 2;
            dst_right += 2;
        }
        src += 18;
    }
    /* WARNING: compiler-diff device, not original code: dead compares of the three stack-parameter addresses, kept
     * by the `#pragma opt_dead_assignments off` around this function (compares and pragma are one device) and
     * deleted after register allocation, so nothing of them reaches the object code. This is the siblings' escape
     * form (docs/CRI_COMPILER.md), but here it does more than the escape: patched GC/1.3.2 with stack parameters
     * escaped from entry (EXP-d21a) without the compares is 278 rows off, like stock GC/1.3.2, also with the stack
     * parameters used directly (round 19, EXP-h19a). They keep the argument pointer live through the loop
     * (EXP-h19b's capture: a phantom neighbour coalesced into r1), which is loop-wide interference, not the
     * stack-slot escape. ADX_DecodeSte4AsSte's compares measure the same (227 rows without them, stock and
     * EXP-d21a) and are marked the same way (owner ruling C89, crit19 #111). The honest form has no compares and no
     * pragma. */
    escaped = (int)&random_state == num_samples;
    escaped = (int)&random_multiplier == num_samples;
    escaped = (int)&random_increment == num_samples;
    delay_left[0] = previous_left;
    delay_left[1] = older_left;
    delay_right[0] = previous_right;
    delay_right[1] = older_right;
    return num_samples;
}
#pragma opt_dead_assignments reset
#pragma opt_propagation reset

/* MISSING CRI COMPILER BEHAVIOUR (not a device, docs/CRI_COMPILER.md): keeps the dead address compare at the end of
 * ADX_DecodeMono4 alive until register allocation (see there). The body is exact with the pragma on; whether it
 * has other dead assignments that the pragma also keeps was not checked. */
#pragma opt_dead_assignments off
int ADX_DecodeMono4(const signed char *input, int num_blocks, short *output, short delay[2],
                short coefficient0, short coefficient1, short *random_state,
                short random_multiplier, short random_increment) {
    int block;
    int i;
    int older;
    int previous;
    int code;
    int key;
    short gain;
    int packed;
    int decoded;
    int quantized;
    int escaped;
    int increment;

    /* MISSING CRI COMPILER BEHAVIOUR (not a device, docs/CRI_COMPILER.md): random_increment is copied into a local because
     * the address compare below makes the parameter itself address-taken; the copy keeps its load in the
     * entry block. The rest of the body is MK Deception's ADX_DecodeMono4 (CC0, adx_dcd5.c) line for line,
     * including its locals (gain no longer has to be declared before the copy). The honest
     * form (no copy, no compare, no pragma) is 2 diff lines (measured 2026-12-05, GC/1.3.2): the
     * random_increment load `lha r30,42(r1)` is scheduled before `addi r28` instead of after `li r10,0`;
     * the same under GC/1.3 and GC/2.5, and every other compiler (1.1, 1.2.5, 1.2.5e) is far off. */
    increment = random_increment;
    previous = delay[0];
    older = delay[1];
    for (block = 0; block < num_blocks; block++) {
        code = *(const short *)input;
        if (code & 0x8000) return block;
        key = *random_state;
        gain = ((code ^ key) & 0x1fff) + 1;
        key = increment + key * random_multiplier;
        *random_state = key;
        *random_state = *random_state & 0x7fff;
        input += 2;
        for (i = 0; i < 16; i++) {
            packed = input[0];
            input++;
            decoded = (packed >> 4) * gain +
                ((coefficient0 * previous + coefficient1 * older) >> 12);
            CLAMP_SAMPLE(decoded);
            quantized = lbl_800911E0[packed & 15];
            output[0] = decoded;
            previous = quantized * gain +
                ((coefficient0 * decoded + coefficient1 * previous) >> 12);
            CLAMP_SAMPLE(previous);
            output[1] = previous;
            older = decoded;
            output += 2;
        }
    }
    /* MISSING CRI COMPILER BEHAVIOUR (not a device, docs/CRI_COMPILER.md): a dead compare of the stack parameter's address,
     * kept by `#pragma opt_dead_assignments off` and deleted after register allocation, so nothing of it
     * reaches the object code. It makes MWCC count the stack slot as escaped (worst-case alias), so the final
     * scheduler orders the random_increment load after the prologue's stmw, as retail does.
     * Measured without the device (natural form, no copy, no pragma): 2 lines on GC/1.3.2, the same on
     * 1.3, 1.3.2r, 2.0 to 2.7 and with 70+ flag sets (also -inline deferred, -g, -schedule on, -fp_contract,
     * -opt level variants, per-function optimizer pragmas); no tested compiler or flag closes it, and a
     * compiler model that treats stack arguments as aliased from entry closes it (not accepted).
     * REVIEW NOTE: whether CRI's compiler build differed or the original source differed is not known.
     * Round 5, natural form, still 2 rows: `block = 0` written before the delay loads, initialised at its
     * declaration or in a `while`; the add written `key * random_multiplier + random_increment`; the increment
     * read into a local inside the outer loop; a `(short)` cast on the sum. */
    escaped = (int)&random_increment == num_blocks;
    delay[0] = previous;
    delay[1] = older;
    return num_blocks;
}
#pragma opt_dead_assignments reset

#include "types.h"
#include "rel/main_rel/load_api.h"
#include "dolphin/vi.h"
#include "dolphin/os/OSCache.h"
#include "dol/mem_util.h"
#include "msl/string.h"
#include "rel/main_rel/heap.h"
#include "ppc_intrinsics.h"
#include "rel/main_rel/globals.h"

/* WARNING: compiler-diff device, not original code: the two stream buffer sizes are volatile, so MWCC reloads them at
 * every use and keeps their loads in order with the volatile stream state below. Measured without the qualifier:
 * lbl_1_data_5184 plain gives 123 rows in fn_1_1304C and 63 in fn_1_1361C; lbl_1_data_5180 plain gives 12 rows in
 * fn_1_1350C (its load moves ahead of the lbl_1_bss_3B28 load, which has the same qualifier). The qualifier may be
 * the original's (the rest of this file's streaming state has it in retail too), but nothing in the bytes shows it.
 * Nothing writes either word, here or in F-Zero AX (read as evidence only: its copy of the 0x8000 size, the word
 * before its "som.c" string, is read 116 times and stored nowhere in main.dol or any REL). AX cannot show the
 * qualifier: its code keeps source order (under -schedule off the plain and the qualified word give the same
 * code, in AX's order).
 * The decoder thread (lbl_1_bss_1810) is never started in either game, so there is no asynchronous reader either.
 * Also measured in fn_1_1350C with plain 5180 (2026-12-20): the compare written 5180 <= 3B28 12 rows, `++` in the
 * compare or in the index 20, the sum operands swapped 20. The two words are initialised .data, so they cannot belong
 * to a qualified stream-state object in .bss; `static`, plain or qualified, and a definition after the code instead
 * of before it change nothing (plain: 127 rows in fn_1_1304C, 21 in fn_1_1361C, 12 in fn_1_1350C). Nothing in any GX
 * module refers to them but this file's code (no relocation from code or data elsewhere).
 * Round 17 (2026-12-20): with 5184 plain, the 127 rows in fn_1_1304C are one block of about a dozen lines, the argument
 * set-up of the first fn_1_45D0 call (retail: all five lis/addi first, then the two loads, __OSCurrHeap then 5184); the
 * rest are branch-displacement shifts. __OSCurrHeap, loaded just before it, is already qualified in the SDK header
 * (OSAlloc.h), so retail's order is that of two chained qualified loads; a plain 5184 load is free to move. Nothing
 * that shapes a plain word's schedule was found that is not a device itself.
 * Round 18 (2026-12-20, tools/capture/belog.py under the unit's compiler GC/2.5, both validity checks true): with 5184
 * plain, fn_1_1304C's PCode is identical up to and including the second value-numbering pass; the first instruction
 * schedule is the first stage that differs. Its dependence graph for the first fn_1_45D0 call lacks one edge, the
 * __OSCurrHeap load -> 5184 load edge that the scheduler (Scheduler.c findsuccessors, volatile_refs) adds only between
 * two qualified accesses. A plain load is ordered only after a store that may alias it, a call, a side-effect
 * instruction or the load that produces its base register; the 5184 load does not use __OSCurrHeap's value, and that
 * block has none of the others before the call; without the edge the 5184 address is formed earlier and the
 * other rows follow. The flag comes only from the object's own qualifier (PCodeInfo.c), so no other declaration of a
 * u32 word orders the load. In GX every read of either word is the first read of it since the function entry, a call
 * or a join, so value numbering never sees a redundant read: the order of loads is the only trace the qualifier leaves
 * in the bytes. */
volatile u32 lbl_1_data_5180 = 0x10000;  /* fzgx-allow: S2 see the WARNING above */
volatile u32 lbl_1_data_5184 = 0x8000;  /* fzgx-allow: S2 see the WARNING above */
char lbl_1_data_5188[] = "som.c";



typedef void (*SomCallback)(u32);

/* The decoder's argument block and its thread (an OSThread and its 0x2000-byte stack: 0x318 + 0x2000 bytes).
 * The stream state below is defined here, before the code, as separate objects: MWCC then addresses the file's
 * .bss through one base (the section start, 0x1800) in fn_1_1304C and fn_1_1361C, which use three and four of them
 * (`lwz r0,0x232C(r31)`), and by name in the functions that use one or two (fn_1_1350C, fn_1_12B88, fn_1_1383C), as
 * retail does. One struct holding the whole area does not match: MWCC then reaches the cursor, request and ready flag
 * through the base in every function (measured, 2026-12-20). */
u8 lbl_1_bss_1800[0x10] __attribute__((aligned(32)));
u8 lbl_1_bss_1810[8984] __attribute__((aligned(16)));

/* A file request of the stream decoder: a file name, where to decode to, and a callback that gets the size. */
typedef struct SomSource {
    char name[0x80];
    u8 *dst;
    SomCallback callback;
} SomSource;

// REVIEW NOTE: inferred. The request object is volatile because retail keeps the three stores of fn_1_12FD4 in source
// order, name[0] first (it becomes the stbu). MWCC's scheduler keeps that order only if the byte store has to stay
// ahead of another instruction, and only two things make that so: the stores are volatile, or they go past the end
// of the declared object (an object declared smaller than 0x80 bytes also matches, measured). With a plain object
// the store of arg1 comes first (5 rows). The other state of this file next to the object (cursor, offset, buffer
// toggle, ready flag) is volatile in retail too. A pointer to volatile inside fn_1_12FD4 gives the same bytes; they
// cannot tell which of the two the original had. fn_1_1304C reads through a plain pointer (a volatile one is 2 rows
// off).
volatile SomSource lbl_1_bss_3B30; /* fzgx-allow: S2 see the REVIEW NOTE above */

extern u8 fn_1_1361C(void *file, void *buffers);
/* The stream reader's byte index (fn_1_1350C). Retail reads, reads, stores and reloads it with no call in between
 * (`lwz r0,0(r6); lwz r5,0(r6); addi; stw r0,0(r6); lwz r5,0(r6)`), which only a qualified access gives; plain C
 * forwards the stored value (15 rows in fn_1_1350C without it, measured 2026-12-20). The bytes prove the qualifier
 * (owner decision C80, after the C79 check). */
volatile u32 lbl_1_bss_3B28; /* fzgx-allow: S2 retail reloads it after its own store (C80) */
/* The stream reader's file position (fn_1_1350C); fn_1_1361C uses the same word as the stream's file offset.
 * WARNING: compiler-diff device, not original code: it is qualified, but nothing writes it outside synchronous
 * code (reset in fn_1_12B88, updated only in fn_1_1350C and fn_1_1361C, which are called directly; the file's only
 * callback, fn_1_1383C, writes lbl_1_bss_3BBC), so no reason for the qualifier is proven and C79/C80 do not cover it.
 * Measured without it (2026-12-20): plain gives 4 rows in fn_1_1350C (load order only: retail loads it before
 * lbl_1_data_5180; with 5180 plain as well the pair stays misordered, 12 rows; the sum's operands swapped, 20).
 * The qualifier is neutral in fn_1_1361C, where the other words of the same stream state need it (cursor 3B28,
 * buffer toggle, ready flag: 23, 112 and 64 rows plain), so it fits a qualified stream state; that is consistency,
 * not proof, and it stays a device (owner decision C80). The stream state is separate objects, not one struct (see
 * lbl_1_bss_1800), so a qualifier on a containing object cannot explain this word either.
 * Round 18 (belog.py, GC/2.5): with this word plain only fn_1_1350C's final schedule (after colouring) differs. At both
 * sums with lbl_1_data_5180 (after the first fn_1_45B2C call, and `+=`) retail's 3B2C-then-5180 order is the
 * scheduler's edge between two qualified loads; a plain 3B2C load has no edge to the 5180 load, which then issues
 * first. So this qualifier stands or falls with 5180's. */
volatile u32 lbl_1_bss_3B2C; /* fzgx-allow: S2 see the WARNING above */
/* The streaming reader's buffer toggle. Retail stores it and reloads it with no call in between (fn_1_1361C:
 * `stb r0,0x23B8(r31); lbz r0,0x23B8(r31)`), which only a qualified access gives, as for lbl_1_bss_3B28 (C80);
 * plain, fn_1_1361C differs by 112 rows. */
volatile u8 lbl_1_bss_3BB8; /* fzgx-allow: S2 retail reloads it after its own store */
/* The streaming reader's DMA-ready flag: cleared before each read, set by the completion callback fn_1_1383C and
 * polled in fn_1_1361C's wait loop (plain: 64 rows in fn_1_1361C). */
volatile s32 lbl_1_bss_3BBC; /* fzgx-allow: S2 set by the DMA completion callback */
extern void fn_8000659C(void);
extern u32 OSIsThreadTerminated(u8 *);

u32 *fn_1_1289C(u32 *raw_args);
u32 *fn_1_1304C(SomSource *source, void *image);
u8 fn_1_1350C(void *arg0, u8 *arg1);

// Decodes a stream from memory: fills in the decoder's arguments and returns the decoded size.
u32 fn_1_12860(u32 arg0, u32 arg1) {
    u32 *state = (u32 *)lbl_1_bss_1800;

    state[0] = arg0;
    state[1] = arg1;
    state[2] = 0;
    return fn_1_1289C(state)[0];
}

/* LOST CODE (docs/LOST_CODE.md): a function that used the decoder's thread object is gone. Only the position of the
 * object is left.
 * STRIPPED-FUNCTION STAND-IN, not original code. MWCC lays out the .bss objects of this file in first-use order;
 * retail places the thread object lbl_1_bss_1810 right after the argument block and before the reader state that
 * fn_1_12B88 uses first (3B28, 3B2C), although the first retail function that uses it is fn_1_13018. A function the
 * linker stripped (it is compiled where it is defined) must have used it here, after fn_1_12860; without one the
 * thread object lands after the request object and every displacement off the file's .bss base in fn_1_1304C and
 * fn_1_1361C moves (measured). fn_1_1289C has a thread entry's shape (one pointer argument, returns a pointer) and
 * fn_1_13018 asks whether the thread has finished, so the lost function probably started the decoder thread; that
 * is inferred, and this stub does not try to be it. It is stripped too (strip_allow.txt). */
static void som_probe_1810(void) { lbl_1_bss_1810[0] = 0; }


typedef struct SomLzssArgs {
    u8 *src;
    u8 *dst;
    void (*callback)(u32 size);
} SomLzssArgs;

u32 *fn_1_1289C(u32 *raw_args) {
    u8 c;
    s32 k;
    u32 size;
    s32 r;
    void (*callback)(u32 size);
    u8 *p;
    u8 *dst;
    u8 *out;
    s32 j;
    u8 text_buf[4096 + 18 - 1];
    s32 i;
    u32 flags;
    u32 end;
    u8 *src;
    SomLzssArgs *args = (SomLzssArgs *)raw_args;

    src = args->src;
    callback = args->callback;
    out = args->dst;
    end = PPC_LWBRX(src, 0) + 8;
    size = PPC_LWBRX(src, 4);
    if (end == 0 || size == 0) {
        return NULL;
    }
    p = src + 8;
    dst = out;
    for (i = 0; i < 4096 - 18; i++) {
        text_buf[i] = 0;
    }
    r = 4096 - 18;
    flags = 0;
    for (;;) {
        if (((flags >>= 1) & 0x100) == 0) {
            if (p - src >= end) {
                break;
            }
            flags = *p++ | 0xFF00;
        }
        if (flags & 1) {
            if (p - src >= end) {
                break;
            }
            c = *p++;
            *dst++ = c;
            text_buf[r++] = c;
            r &= 4096 - 1;
        } else {
            if (p - src >= end) {
                break;
            }
            i = p[0];
            if (p + 1 - src >= end) {
                break;
            }
            j = p[1];
            p += 2;
            i |= (j & 0xF0) << 4;
            j = (j & 0x0F) + 2;
            for (k = 0; k <= j; k++) {
                c = text_buf[(i + k) & (4096 - 1)];
                *dst++ = c;
                text_buf[r++] = c;
                r &= 4096 - 1;
            }
        }
    }
    if (callback != NULL) {
        callback(size);
    }
    /* Retail returns this stack-slot address; fn_1_12860 immediately reads it.
     * Preserve the original lifetime bug rather than inventing static storage. */
    return &size;
}


// Loads an LZSS-compressed file (Okumura layout: N = 4096 ring window, F = 18,
// start position N - F): an 8-byte header (compressed size, decompressed size)
// followed by flag-byte coded literals and 12/4-bit back references.
// Returns the decompressed size, or 0 on failure.
u32 fn_1_12B88(char *path, u8 *out, u8 *ctx) {
    u8 file[0x5c];
    u32 hdr[2];
    u8 window[0x1000 + 18 - 1];
    u32 offset;
    u32 r;
    u32 pos;
    u8 *dst;
    u32 flags;
    u32 end;
    u32 size;
    int len;
    int k;
    s32 i;
    int n = 0x1000 - 18;
    u8 c;

    lbl_1_bss_3B28 = 0;
    lbl_1_bss_3B2C = 0;
    if (fn_1_45730(path, &file) == 0) {
        return 0;
    }
    // Header words are stored big-endian in the stream and read back little-endian.
    hdr[0] = fn_1_1350C(&file, ctx) << 24;
    hdr[0] |= fn_1_1350C(&file, ctx) << 16;
    hdr[0] |= fn_1_1350C(&file, ctx) << 8;
    hdr[0] |= fn_1_1350C(&file, ctx);
    hdr[1] = fn_1_1350C(&file, ctx) << 24;
    hdr[1] |= fn_1_1350C(&file, ctx) << 16;
    hdr[1] |= fn_1_1350C(&file, ctx) << 8;
    hdr[1] |= fn_1_1350C(&file, ctx);
    end = PPC_LWBRX(hdr, 0) + 8;
    size = PPC_LWBRX(hdr, 4);
    if (end == 0 || size == 0) {
        return 0;
    }
    dst = out;
    pos = 8;
    for (i = 0; i < n; i++) {
        window[i] = 0;
    }
    r = n;
    flags = 0;
    for (;;) {
        flags >>= 1;
        if (!(flags & 0x100)) {
            if (pos >= end) {
                break;
            }
            flags = fn_1_1350C(&file, ctx) | 0xFF00;
            pos++;
        }
        if (flags & 1) {
            if (pos >= end) {
                break;
            }
            c = fn_1_1350C(&file, ctx);
            *dst++ = c;
            pos++;
            window[r++] = c;
            r &= 0xFFF;
        } else {
            if (pos >= end) {
                break;
            }
            offset = fn_1_1350C(&file, ctx);
            if (pos + 1 >= end) {
                break;
            }
            c = fn_1_1350C(&file, ctx);
            offset |= (c & 0xF0) << 4;
            len = (c & 0x0F) + 2;
            pos += 2;
            for (k = 0; k <= len; k++) {
                c = window[(offset + k) & 0xFFF];
                *dst++ = c;
                window[r++] = c;
                r &= 0xFFF;
            }
        }
    }
    fn_1_45850(&file);
    return size;
}

u32 fn_1_12F78(void *arg0, u32 arg1) {
    strcpy((char *)&lbl_1_bss_3B30, (const char *)arg0);
    lbl_1_bss_3B30.dst = (u8 *)arg1;
    lbl_1_bss_3B30.callback = 0;
    return *fn_1_1304C((SomSource *)&lbl_1_bss_3B30, 0);
}

u32 fn_1_12FD4(u32 arg0, u32 arg1, u32 arg2) {
    u32 *t0;
    lbl_1_bss_3B30.name[0] = 0;
    lbl_1_bss_3B30.dst = (u8 *)arg1;
    lbl_1_bss_3B30.callback = 0;
    t0 = fn_1_1304C((SomSource *)&lbl_1_bss_3B30, (void *)arg0);
    return *t0;
}

u32 fn_1_13018(void) {
    fn_8000659C();
    return OSIsThreadTerminated(lbl_1_bss_1810) == 0;
}

/* LZSS decoder: 4 KB ring buffer, 12-bit offsets, 4-bit lengths (threshold 2). */
u32 *fn_1_1304C(SomSource *source, void *image) {
    u32 size;
    void *buffers[2];
    u32 header[2];
    u8 file[0x5c];
    u8 window[0x1000 + 0x12 - 1];
    int offset;
    int r;
    u32 pos;
    u8 *out;
    u32 flags;
    u8 *dst;
    u32 end;
    SomCallback callback;
    int len;
    int k;
    long i;
    u8 c;


    dst = source->dst;
    callback = source->callback;
    lbl_1_bss_3B28 = 0;
    lbl_1_bss_3B2C = 0;
    lbl_1_bss_3BB8 = 0;
    if (image != 0) {
        fn_80008BA8(file, image, 0x5c);
    } else if (fn_1_45730(source, file) == 0) {
        return 0;
    }

    buffers[0] = fn_1_45D0(__OSCurrHeap, lbl_1_data_5184, lbl_1_data_5188, 0x243);
    buffers[1] = fn_1_45D0(__OSCurrHeap, lbl_1_data_5184, lbl_1_data_5188, 0x244);

    header[0] = fn_1_1361C(file, buffers) << 24;
    header[0] |= fn_1_1361C(file, buffers) << 16;
    header[0] |= fn_1_1361C(file, buffers) << 8;
    header[0] |= fn_1_1361C(file, buffers);
    header[1] = fn_1_1361C(file, buffers) << 24;
    header[1] |= fn_1_1361C(file, buffers) << 16;
    header[1] |= fn_1_1361C(file, buffers) << 8;
    header[1] |= fn_1_1361C(file, buffers);

    end = PPC_LWBRX(header, 0) + 8;
    size = PPC_LWBRX(header, 4);
    if (end == 0 || size == 0) {
        return 0;
    }

    out = dst;
    pos = 8;
    for (i = 0; i < 0xfee; i++) {
        window[i] = 0;
    }
    r = 0xfee;
    flags = 0;
    for (;;) {
        flags >>= 1;
        if ((flags & 0x100) == 0) {
            if (pos >= end) {
                break;
            }
            flags = fn_1_1361C(file, buffers) | 0xff00;
            pos++;
        }
        if (flags & 1) {
            if (pos >= end) {
                break;
            }
            c = fn_1_1361C(file, buffers);
            *out++ = c;
            pos++;
            window[r] = c;
            r++;
            r &= 0xfff;
        } else {
            if (pos >= end) {
                break;
            }
            offset = fn_1_1361C(file, buffers);
            if (pos + 1 >= end) {
                break;
            }
            len = fn_1_1361C(file, buffers);
            pos += 2;
            offset |= (len & 0xf0) << 4;
            len = (len & 0xf) + 2;
            for (k = 0; k <= len; k++) {
                c = window[(offset + k) & 0xfff];
                *out++ = c;
                window[r] = c;
                r++;
                r &= 0xfff;
            }
        }
    }

    fn_1_45850(file);
    fn_1_46B4(__OSCurrHeap, buffers[1], lbl_1_data_5188, 0x277);
    fn_1_46B4(__OSCurrHeap, buffers[0], lbl_1_data_5188, 0x278);
    if (callback != 0) {
        callback(size);
    }
    return &size;
}




u8 fn_1_1350C(void *arg0, u8 *arg1) {
    s32 size;
    u8 result;
    if (lbl_1_bss_3B28 == 0) {
        size = lbl_1_data_5180;
        if (lbl_1_bss_3B2C + lbl_1_data_5180 > fn_1_45B2C(arg0)) {
            size = (fn_1_45B2C(arg0) - lbl_1_bss_3B2C + 0x1F) & ~0x1F;
        }
        if (size > 0) {
            fn_1_458A0(arg0, arg1, size, lbl_1_bss_3B2C);
        }
        lbl_1_bss_3B2C += lbl_1_data_5180;
    }
    result = arg1[lbl_1_bss_3B28];
    lbl_1_bss_3B28++;
    if (lbl_1_bss_3B28 >= lbl_1_data_5180) {
        lbl_1_bss_3B28 = 0;
    }
    return result;
}

extern void fn_1_45964(void *a, void *buf, int n, u32 off, void *cb);
extern void fn_1_1383C(void);
extern void fn_8000659C(void);
extern void fn_1_3308(void);
extern void fn_1_D3214(void);

u8 fn_1_1361C(void *a, void *b_ptr) {
    u32 *b = (u32 *)b_ptr;
    int n;

    if (lbl_1_bss_3B2C == 0) {
        n = lbl_1_data_5184;
        lbl_1_bss_3BB8 = 0;
        if (lbl_1_bss_3B2C + lbl_1_data_5184 > fn_1_45B2C(a)) {
            n = ((fn_1_45B2C(a) - lbl_1_bss_3B2C) + 0x1f) & ~0x1f;
        }
        if (n > 0) {
            DCInvalidateRange((void *)b[lbl_1_bss_3BB8], lbl_1_data_5184);
            lbl_1_bss_3BBC = 0;
            fn_1_45964(a, (void *)b[lbl_1_bss_3BB8], n, lbl_1_bss_3B2C, fn_1_1383C);
        }
        lbl_1_bss_3B2C += lbl_1_data_5184;
        lbl_1_bss_3BB8 = 1 - lbl_1_bss_3BB8;
    }

    if (lbl_1_bss_3B28 == 0) {
        n = lbl_1_data_5184;
        if (lbl_1_bss_3B2C + lbl_1_data_5184 > fn_1_45B2C(a)) {
            n = ((fn_1_45B2C(a) - lbl_1_bss_3B2C) + 0x1f) & ~0x1f;
        }
        while (lbl_1_bss_3BBC == 0) {
            fn_8000659C();
            fn_1_3308();
            fn_1_D3214();
            VIWaitForRetrace();
        }
        if (n > 0) {
            DCInvalidateRange((void *)b[lbl_1_bss_3BB8], lbl_1_data_5184);
            lbl_1_bss_3BBC = 0;
            fn_1_45964(a, (void *)b[lbl_1_bss_3BB8], n, lbl_1_bss_3B2C, fn_1_1383C);
        }
        lbl_1_bss_3B2C += lbl_1_data_5184;
        lbl_1_bss_3BB8 = 1 - lbl_1_bss_3BB8;
    }

    {
        u8 *buf = (u8 *)b[lbl_1_bss_3BB8];
        u8 ret = buf[lbl_1_bss_3B28];
        lbl_1_bss_3B28 = lbl_1_bss_3B28 + 1;
        if (lbl_1_bss_3B28 >= lbl_1_data_5184) lbl_1_bss_3B28 = 0;
        return ret;
    }
}

void fn_1_1383C(void) {
    lbl_1_bss_3BBC = 1;
}

/* MWCC emits .bss objects defined after code in reverse definition order. */
u8 lbl_1_bss_3BC0[0x20] __attribute__((aligned(32)));

#include "types.h"
#include "msl/string.h"
#include "gqr.h"

typedef struct JpegInfo {
    u16 height;
    u16 width;
    u32 format;
} JpegInfo;

typedef struct JpegInfoWH {
    u16 width;
    u16 height;
    u32 format;
} JpegInfoWH;

typedef struct ImgComponent {
    u32 width;
    u32 height;
    u8 *base;
    u8 *dest;
    u32 unk_10;
    u32 unk_14;
    u8 pad_18[0x11];
    u8 hshift;
    u8 vshift;
    u8 pad_2B[0x5];
} ImgComponent;

typedef struct JpegDec {
    u8 pad_0[0x400];
    u8 *ptr;
    u8 *scan;
    u16 unk_408;
    u16 unk_40A;
    u16 unk_40C;
    u16 unk_40E;
    u8 pad_410[0x4];
    u32 unk_414;
    u8 unk_418;
    u8 unk_419;
    u8 unk_41A;
    u8 unk_41B;
    u8 unk_41C;
    u8 unk_41D;
    u8 unk_41E;
    u8 format;
    u8 pad_420[0x330];
    u8 *blocks[16];
    u8 pad_790[0x10];
    u16 unk_7A0;
    u8 pad_7A2[0x4];
    u16 unk_7A6;
    u16 unk_7A8;
    u16 unk_7AA;
    u16 unk_7AC;
    u16 restart;
    u16 restartLeft;
    u8 pad_7B2[0x2];
    u8 *heap;
    u32 gqr2;
    u32 gqr5;
    u32 gqr6;
    u32 gqr7;
} JpegDec;

typedef struct JpegCtx {
    u8 *data;
    JpegDec *dec;
} JpegCtx;

typedef struct ProfRec {
    u32 t0_start;
    u32 t0_end;
    u32 t2_start;
    u32 t2_end;
    u32 t1_start;
    u32 t1_end;
    u32 t3_start;
    u32 t3_end;
    u32 t0_total;
    u32 t2_total;
    u32 t1_total;
    u32 t3_total;
    u32 t0_max;
    u32 count;
} ProfRec;

extern ProfRec lbl_801789C0[];
extern void PPCMtmmcr0(u32 value);
extern void PPCMtmmcr1(u32 value);
extern u32 PPCMfpmc1(void);
extern u32 PPCMfpmc2(void);
extern u32 PPCMfpmc3(void);
extern u32 PPCMfpmc4(void);
extern void DCStoreRange(void *, u32);
extern u8 fn_8003A1CC(JpegDec *);
extern u8 fn_80039C40(JpegDec *);
extern u8 fn_80039E48(JpegDec *);
extern u8 fn_8003A3D4(JpegDec *);
extern void fn_8003AB08(JpegDec *dec);
extern void fn_8003B010(JpegDec *dec);
extern void fn_8003BB30(u8 *out, u8 *y, u8 *u, u8 *v, u32 width);
extern void fn_8003B9AC(u8 *out, u8 *y, u8 *u, u8 *v, u32 width);
extern void fn_8003BD78(u8 *out, u8 *y, u8 *u, u8 *v, u8 *alpha);
extern void fn_8003BCE4(u8 *out, u8 *y, u8 *u, u8 *v, u8 *alpha);
extern u32 GXGetTexBufferSize(u16 width, u16 height, u32 format, u8 mipmap, u8 max_lod);

#define DEC_COMP(dec) ((ImgComponent *)((u8 *)(dec) + 0x6C8))

int fn_8003BE1C(u8 *data, JpegInfo *info) {
    u8 hsamp[4];
    u8 vsamp[4];
    u8 id[4];
    u8 tq[4];
    u8 count;
    u8 i;
    u8 c;
    u8 marker;
    u8 soi0;
    u8 soi1;
    u16 len;
    u32 j;

    memset(info, 0, 8);
    soi0 = *data++;
    soi1 = *data++;
    if (soi0 != 0xFF || soi1 != 0xD8) {
        return 0;
    }
    while (1) {
        if (*data++ != 0xFF) {
            return 0;
        }
        while (*data == 0xFF) {
            data++;
        }
        marker = *data++;
        if (marker == 0xC0) {
            info->width = data[4] | (data[3] << 8);
            info->height = data[6] | (data[5] << 8);
            count = data[7];
            data += 8;
            if (count != 3) {
                return 0;
            }
            /* REVIEW NOTE: inferred. The bytes show only the arrays' 8 frame bytes: retail's frame is 64, and with no
             * array it is 56 (40 rows); one 4-byte array leaves 48 rows. The same arrays declared and never written
             * give the same code (crit18), so the stores are not needed by the bytes and emit nothing (GC/1.2.5n
             * drops them). They are inferred from the SOF component layout: each component's identifier and
             * quantization table selector, in the field order of the same loop in THPDec.c fn_80039C40 (id,
             * sampling, tq). An unread `u8 quant[8]` stood here before. */
            for (i = 0; i < count; i++) {
                id[i] = *data++;
                c = *data++;
                hsamp[i] = c >> 4;
                vsamp[i] = c & 0xF;
                tq[i] = *data++;
            }
            if (hsamp[0] / hsamp[1] == 2 && hsamp[0] / hsamp[2] == 2) {
                if (vsamp[0] / vsamp[1] == 2 && vsamp[0] / vsamp[2] == 2) {
                    info->format = 4;
                } else if (vsamp[0] == vsamp[1] && vsamp[0] == vsamp[2]) {
                    info->format = 2;
                }
            } else if (hsamp[0] == hsamp[1] && hsamp[0] == hsamp[2]) {
                if (vsamp[0] == vsamp[1] && vsamp[0] == vsamp[2]) {
                    info->format = 1;
                }
            } else {
                return 0;
            }
            break;
        } else if (marker >= 0xC0 && marker <= 0xFE) {
            len = data[1] | (data[0] << 8);
            data += 2;
            for (j = 0; j < (len - 2); j++) {
                data++;
            }
        } else {
            return 0;
        }
    }
    return 1;
}

/* Align the work area and hand out the sixteen 0x80-byte coefficient blocks.
 * REVIEW NOTE: inferred from the SDK THP decoder this code adapts. Its THPVideoDecode sets the same counter of 33
 * (0x21 below) and calls a static __THPSetupBuffers (CC0 pikmin2 and mp4 THPDec.c; sms at
 * libs/dolphin/src/thp/THPDec.c) that rounds the work area up to 32 bytes and points each MCU buffer at the next 64
 * coefficients with a u8 counter, as here. Retail has no out-of-line copy, so it is an inline; the name is ours.
 * Written open in fn_8003C1A4 its counter no longer shares the zero register of the field resets (62 rows,
 * GC/1.2.5n). It replaces a one-caller JpegDecInit that held all of the decoder setup. */
static inline void JpegSetupBuffers(JpegDec *dec) {
    u8 i;
    u8 *buf;

    buf = (u8 *)(((u32)dec->heap + 0x1F) & ~0x1F);
    dec->heap = buf + 0x800;
    for (i = 0; i < 16; i++) {
        dec->blocks[i] = buf + i * 0x80;
    }
}

/* APPn marker segment: skip it. Every marker of fn_8003C1A4's loop is read by a handler that returns a status
 * (`r = handler(dec); if (r != 0) goto failed;`), as in the SDK's THP decoder (THPVideoDecode's __THPRead* handlers,
 * CC0 decomps of the THP library); this one cannot fail. Small enough to be inlined.
 * WARNING: compiler-diff device, not original code: a one-caller status handler kept for its GC/1.2.5n frame home.
 * The SDK's THPVideoDecode skips APPn and COM segments inline (CC0 pikmin2/sms THPDec.c) and gives a status only
 * to handlers that can fail; the DD segment as the handler matches equally, so the bytes do not choose this one
 * (crit15 #86). It replaces the larger SegLen/SkipSegment pair. The handler and its name are ours. What the bytes
 * need is an inlined call whose result is assigned: it gives the frame home retail has (64 bytes, GC/1.2.5n), while
 * the COM and restart segments stay open code (as handlers too: 78 and 20 rows; the previous SegLen/SkipSegment pair is no longer needed).
 * Round 17: the frame is exactly 8 bytes short without it (APPn as a void handler, 22 rows, all frame offsets). The
 * marker read as an inline `u8 NextMarker(JpegDec *)` plus a void APPn skip is also exact (0 rows) but is two
 * one-caller helpers. A second caller exists: fn_8003BE1C reads its markers with the same three statements. Sharing
 * `NextMarker(u8 **pp)` between both (`&dec->ptr`, `&data`) leaves fn_8003C1A4 exact but grows fn_8003BE1C's frame
 * by 8 (64 -> 72, 52 rows), because an assigned inline result reserves a home there too, so it cannot be shared.
 * Open-coded APPn with the marker helper: 78 rows (retail's len/j sit one register higher, as inline locals).
 * Round 18: open-coded APPn (with or without JpegSetupBuffers) is 100 rows with the u16 length at every declaration
 * position (j/len one register off) and 29 with a u32 length (registers right, but the `clrlwi` and the dead trailing
 * branch go with the u16; 22 of the 29 are frame rows); j as int/u16/u8 99/115/76, the loop on `bad` or `k` 100,
 * while and `+`/`*256` spellings 99-101. The SDK's error tail (one errorCode set before a shared exit) 28-43. F-Zero AX
 * has no JPEG marker parser (masked search of its DOL and RELs for the marker compares and this file's functions:
 * 0 hits), so no second game can decide it. */
static inline u8 SkipAppSegment(JpegDec *dec) {
    u32 j;
    u16 len;

    len = (dec->ptr[0] << 8) | dec->ptr[1];
    for (j = 0; j < len; j++) {
        dec->ptr++;
    }
    return 0;
}

int fn_8003C1A4(JpegCtx *ctx, u8 *status, JpegDec *work, u8 *data, JpegInfoWH *info) {
    u8 found;
    u8 marker;
    u8 r;

    u32 bad;
    u32 seglen;
    u32 k;
    JpegDec *dec = work;

    bad = 0;
    switch (info->format) {
    case 1:
        bad = info->width % 8u;
        bad |= info->height % 8u;
        break;
    case 2:
        bad = info->width % 16u;
        bad |= info->height % 8u;
        break;
    case 4:
        bad = info->width % 16u;
        bad |= info->height % 16u;
        break;
    }
    if (bad != 0 || info->width > 0x400 || info->height > 0x400) {
        goto bad_size; /* shared error tail */
    }
    ctx->data = data;
    ctx->dec = dec;
    if (dec == NULL) {
        goto no_buffer; /* shared error tail */
    }
    memset(dec, 0, sizeof(JpegDec));
    dec->heap = (u8 *)dec;
    dec->heap += 0x7E0;
    dec->ptr = dec->scan;
    dec->unk_414 = 0x21;
    dec->unk_7AA = 0;
    dec->unk_7AC = 0;
    dec->unk_7A6 = 0;
    dec->unk_41D = 0;
    dec->unk_40C = 0;
    dec->unk_40E = 0;
    dec->unk_418 = 0;
    dec->unk_419 = 0;
    JpegSetupBuffers(dec);
    dec->ptr = ctx->data;
    found = 0;
    do {
        if (*dec->ptr++ != 0xFF) {
            goto bad_marker; /* shared error tail */
        }
        while (*dec->ptr == 0xFF) {
            dec->ptr++;
        }
        marker = *dec->ptr++;
        if (marker <= 0xD7) {
            if (marker == 0xC4) {
                r = fn_8003A1CC(dec);
                if (r != 0) {
                    goto failed; /* shared error tail */
                }
            } else if (marker == 0xC0) {
                r = fn_80039C40(dec);
                dec->format = info->format;
                if (r != 0) {
                    goto failed; /* shared error tail */
                }
            } else {
                *status = 5;
                return 0;
            }
        } else if (marker >= 0xD8 && marker <= 0xDF) {
            if (marker == 0xDD) {
                dec->unk_41E = 1;
                dec->ptr += 2;
                dec->restart = (dec->ptr[0] << 8) | dec->ptr[1];
                dec->ptr += 2;
                dec->restartLeft = dec->restart;
            } else if (marker == 0xDB) {
                r = fn_80039E48(dec);
                if (r != 0) {
                    goto failed; /* shared error tail */
                }
            } else if (marker == 0xDA) {
                r = fn_8003A3D4(dec);
                if (r != 0) {
                    goto failed; /* shared error tail */
                }
                found = 1;
                dec->scan = dec->ptr;
            } else if (marker != 0xD8) {
                *status = 5;
                return 0;
            }
        } else if (marker < 0xE0) {
        } else if (marker >= 0xE0 && marker <= 0xEF) {
            r = SkipAppSegment(dec);
            if (r != 0) {
                goto failed; /* shared error tail */
            }
        } else if (marker == 0xFE) {
            seglen = (dec->ptr[0] << 8) | dec->ptr[1];
            dec->ptr += 2;
            for (k = 0; k < seglen - 2; k++) {
                dec->ptr++;
            }
        } else {
            *status = 5;
            return 0;
        }
    } while (!found);
    *status = 0;
    return 1;

no_buffer:
    *status = 2;
    goto fail; /* Keep the verified branch to fail. */
bad_marker:
    *status = 1;
    goto fail; /* Keep the verified branch to fail. */
failed:
    *status = r;
    goto fail; /* Keep the verified branch to fail. */
bad_size:
    *status = 13;
fail:
    return 0;
}

void fn_8003C6D0(JpegCtx *handle, u8 *dst, u32 width, u32 height) {
    u32 stride;
    u8 vsub;
    u8 hsub;
    u32 h;
    s32 hraw;
    s32 vraw;
    u32 i;
    u32 ystride;
    u32 cstride;
    u32 w;
    u8 *out;
    u8 *y;
    u8 *u;
    u8 *v;
    JpegDec *dec;

    out = dst - 2;
    dec = handle->dec;
    dec->ptr = dec->scan;
    dec->unk_414 = 0x21;
    dec->unk_7AA = 0;
    dec->unk_7AC = 0;
    dec->unk_7A6 = 0;
    dec->unk_41D = 0;
    dec->unk_40C = 0;
    dec->unk_40E = 0;
    w = (dec->unk_408 > width) ? width : dec->unk_408;
    h = dec->unk_40A;
    if (h > height) {
        h = height;
    }
    hraw = dec->unk_41A - DEC_COMP(dec)[0].hshift;
    vraw = dec->unk_41B - DEC_COMP(dec)[0].vshift;
    ystride = DEC_COMP(dec)[0].width;
    cstride = DEC_COMP(dec)[1].width;
    {
        u32 j;
        for (j = 0; j < dec->unk_41C; j++) {
            DEC_COMP(dec)[j].dest = DEC_COMP(dec)[j].base;
        }
    }
    dec->unk_7AC = 0;
    PPCMtmmcr1(0);
    PPCMtmmcr0(0);
    lbl_801789C0[5].t0_start = PPCMfpmc4();
    lbl_801789C0[5].t1_start = PPCMfpmc3();
    lbl_801789C0[5].t2_start = PPCMfpmc2();
    lbl_801789C0[5].t3_start = PPCMfpmc1();
    PPCMtmmcr0(0x8B);
    PPCMtmmcr1(0x78400000);
    dec->gqr2 = gqr_get2();
    gqr_set2_decode();
    dec->gqr5 = gqr_get5();
    gqr_set5_decode();
    dec->gqr6 = gqr_get6();
    gqr_set6_decode();
    dec->gqr7 = gqr_get7();
    gqr_set7_decode();
    stride = width * 2;
    vsub = vraw;
    hsub = hraw;
    while (dec->unk_7AC < h) {
        dec->unk_7AA = 0;
        fn_8003AB08(dec);
        dec->unk_7AC += dec->unk_7A8;
        y = DEC_COMP(dec)[0].dest - 2;
        u = DEC_COMP(dec)[1].dest - 2;
        v = DEC_COMP(dec)[2].dest - 2;
        if (hsub == 0) {
            for (i = 0; i < dec->unk_7A8; i++) {
                fn_8003BB30(out, y, u, v, w);
                out += stride;
                y += ystride;
                u += cstride;
                v += cstride;
            }
        } else if (vsub == 0) {
            for (i = 0; i < dec->unk_7A8; i++) {
                fn_8003B9AC(out, y, u, v, w);
                out += stride;
                y += ystride;
                u += cstride;
                v += cstride;
            }
        } else {
            for (i = 0; i < dec->unk_7A8; i += 2) {
                fn_8003B9AC(out, y, u, v, w);
                out += stride;
                y += ystride;
                fn_8003B9AC(out, y, u, v, w);
                out += stride;
                y += ystride;
                u += cstride;
                v += cstride;
            }
        }
    }
    PPCMtmmcr1(0);
    PPCMtmmcr0(0);
    lbl_801789C0[5].count++;
    lbl_801789C0[5].t0_end = PPCMfpmc4();
    lbl_801789C0[5].t1_end = PPCMfpmc3();
    lbl_801789C0[5].t2_end = PPCMfpmc2();
    lbl_801789C0[5].t3_end = PPCMfpmc1();
    {
        u32 d = lbl_801789C0[5].t0_end - lbl_801789C0[5].t0_start;
        u32 max = lbl_801789C0[5].t0_max;
        if (d > max) {
            max = d;
        }
        lbl_801789C0[5].t0_max = max;
    }
    lbl_801789C0[5].t0_total += lbl_801789C0[5].t0_end - lbl_801789C0[5].t0_start;
    lbl_801789C0[5].t1_total += lbl_801789C0[5].t1_end - lbl_801789C0[5].t1_start;
    lbl_801789C0[5].t2_total += lbl_801789C0[5].t2_end - lbl_801789C0[5].t2_start;
    lbl_801789C0[5].t3_total += lbl_801789C0[5].t3_end - lbl_801789C0[5].t3_start;
    PPCMtmmcr0(0x8B);
    PPCMtmmcr1(0x78400000);
    PPCMtmmcr1(0);
    PPCMtmmcr0(0);
    lbl_801789C0[9].t0_start = PPCMfpmc4();
    lbl_801789C0[9].t1_start = PPCMfpmc3();
    lbl_801789C0[9].t2_start = PPCMfpmc2();
    lbl_801789C0[9].t3_start = PPCMfpmc1();
    PPCMtmmcr0(0x8B);
    PPCMtmmcr1(0x78400000);
    DCStoreRange(dst, width * height * 2);
    PPCMtmmcr1(0);
    PPCMtmmcr0(0);
    lbl_801789C0[9].count++;
    lbl_801789C0[9].t0_end = PPCMfpmc4();
    lbl_801789C0[9].t1_end = PPCMfpmc3();
    lbl_801789C0[9].t2_end = PPCMfpmc2();
    lbl_801789C0[9].t3_end = PPCMfpmc1();
    {
        u32 d = lbl_801789C0[9].t0_end - lbl_801789C0[9].t0_start;
        u32 max = lbl_801789C0[9].t0_max;
        if (d > max) {
            max = d;
        }
        lbl_801789C0[9].t0_max = max;
    }
    lbl_801789C0[9].t0_total += lbl_801789C0[9].t0_end - lbl_801789C0[9].t0_start;
    lbl_801789C0[9].t1_total += lbl_801789C0[9].t1_end - lbl_801789C0[9].t1_start;
    lbl_801789C0[9].t2_total += lbl_801789C0[9].t2_end - lbl_801789C0[9].t2_start;
    lbl_801789C0[9].t3_total += lbl_801789C0[9].t3_end - lbl_801789C0[9].t3_start;
    PPCMtmmcr0(0x8B);
    PPCMtmmcr1(0x78400000);
    gqr_put2(dec->gqr2);
    gqr_put5(dec->gqr5);
    gqr_put6(dec->gqr6);
    gqr_put7(dec->gqr7);
}

void fn_8003CBB0(JpegCtx *handle, u8 *tileY, u8 *tileU, u8 *tileV) {
    JpegDec *dec;
    u32 i;
    u32 csize;
    u32 ysize;

    dec = handle->dec;
    dec->ptr = dec->scan;
    dec->unk_414 = 0x21;
    dec->unk_7AA = 0;
    dec->unk_7AC = 0;
    dec->unk_7A6 = 0;
    dec->unk_41D = 0;
    dec->unk_40C = 0;
    dec->unk_40E = 0;
    dec->unk_7AC = 0;
    DEC_COMP(dec)[0].dest = tileY;
    if (dec->unk_41C >= 2) {
        DEC_COMP(dec)[1].dest = tileU;
    }
    if (dec->unk_41C >= 3) {
        DEC_COMP(dec)[2].dest = tileV;
    }
    dec->gqr2 = gqr_get2();
    gqr_set2_decode();
    dec->gqr5 = gqr_get5();
    gqr_set5_decode();
    dec->gqr6 = gqr_get6();
    gqr_set6_decode();
    dec->gqr7 = gqr_get7();
    gqr_set7_decode();
    while (dec->unk_7AC < dec->unk_40A) {
        dec->unk_7AA = 0;
        fn_8003B010(dec);
        dec->unk_7AC += dec->unk_7A8;
        for (i = 0; i < dec->unk_41C; i++) {
            DEC_COMP(dec)[i].dest += (DEC_COMP(dec)[i].unk_10 * (dec->unk_7A0 * DEC_COMP(dec)[i].unk_14)) << 6;
        }
    }
    PPCMtmmcr1(0);
    PPCMtmmcr0(0);
    lbl_801789C0[2].t0_start = PPCMfpmc4();
    lbl_801789C0[2].t1_start = PPCMfpmc3();
    lbl_801789C0[2].t2_start = PPCMfpmc2();
    lbl_801789C0[2].t3_start = PPCMfpmc1();
    PPCMtmmcr0(0x8B);
    PPCMtmmcr1(0x78400000);
    ysize = DEC_COMP(dec)[0].width * DEC_COMP(dec)[0].height;
    csize = DEC_COMP(dec)[1].width * DEC_COMP(dec)[1].height;
    DCStoreRange(tileY, ysize);
    DCStoreRange(tileU, csize);
    DCStoreRange(tileV, csize);
    PPCMtmmcr1(0);
    PPCMtmmcr0(0);
    lbl_801789C0[2].count++;
    lbl_801789C0[2].t0_end = PPCMfpmc4();
    lbl_801789C0[2].t1_end = PPCMfpmc3();
    lbl_801789C0[2].t2_end = PPCMfpmc2();
    lbl_801789C0[2].t3_end = PPCMfpmc1();
    {
        u32 d = lbl_801789C0[2].t0_end - lbl_801789C0[2].t0_start;
        u32 max = lbl_801789C0[2].t0_max;
        if (d > max) {
            max = d;
        }
        lbl_801789C0[2].t0_max = max;
    }
    lbl_801789C0[2].t0_total += lbl_801789C0[2].t0_end - lbl_801789C0[2].t0_start;
    lbl_801789C0[2].t1_total += lbl_801789C0[2].t1_end - lbl_801789C0[2].t1_start;
    lbl_801789C0[2].t2_total += lbl_801789C0[2].t2_end - lbl_801789C0[2].t2_start;
    lbl_801789C0[2].t3_total += lbl_801789C0[2].t3_end - lbl_801789C0[2].t3_start;
    PPCMtmmcr0(0x8B);
    PPCMtmmcr1(0x78400000);
    gqr_put2(dec->gqr2);
    gqr_put5(dec->gqr5);
    gqr_put6(dec->gqr6);
    gqr_put7(dec->gqr7);
}

void fn_8003CE74(JpegCtx *handle, u8 *dst, u8 alpha) {
    JpegDec *dec;
    u8 *out;
    u8 *y;
    u8 *u;
    u8 *v;
    u8 *yy;
    u8 *uu;
    u8 *vv;
    u32 row;
    u32 tile;
    u32 k;
    u32 tiles;
    u32 ystride;
    u32 cstride;
    u32 ystride3;
    u32 cstride3;
    u8 hsub;
    u8 vsub;

    out = dst;
    dec = handle->dec;
    dec->ptr = dec->scan;
    dec->unk_414 = 0x21;
    dec->unk_7AA = 0;
    dec->unk_7AC = 0;
    dec->unk_7A6 = 0;
    dec->unk_41D = 0;
    dec->unk_40C = 0;
    dec->unk_40E = 0;
    hsub = dec->unk_41A - DEC_COMP(dec)[0].hshift;
    vsub = dec->unk_41B - DEC_COMP(dec)[0].vshift;
    ystride = DEC_COMP(dec)[0].width;
    cstride = DEC_COMP(dec)[1].width;
    for (k = 0; k < dec->unk_41C; k++) {
        DEC_COMP(dec)[k].dest = DEC_COMP(dec)[k].base;
    }
    dec->unk_7AC = 0;
    PPCMtmmcr1(0);
    PPCMtmmcr0(0);
    lbl_801789C0[5].t0_start = PPCMfpmc4();
    lbl_801789C0[5].t1_start = PPCMfpmc3();
    lbl_801789C0[5].t2_start = PPCMfpmc2();
    lbl_801789C0[5].t3_start = PPCMfpmc1();
    PPCMtmmcr0(0x8B);
    PPCMtmmcr1(0x78400000);
    dec->gqr2 = gqr_get2();
    gqr_set2_decode();
    dec->gqr5 = gqr_get5();
    gqr_set5_decode();
    dec->gqr6 = gqr_get6();
    gqr_set6_decode();
    dec->gqr7 = gqr_get7();
    gqr_set7_decode();
    ystride3 = ystride * 3;
    cstride3 = cstride * 3;
    tiles = ystride >> 2;
    while (dec->unk_7AC < dec->unk_40A) {
        dec->unk_7AA = 0;
        fn_8003AB08(dec);
        dec->unk_7AC += dec->unk_7A8;
        y = DEC_COMP(dec)[0].dest;
        u = DEC_COMP(dec)[1].dest;
        v = DEC_COMP(dec)[2].dest;
        if (hsub == 0) {
            for (row = 0; row < (dec->unk_7A8 >> 2); row++) {
                for (tile = 0; tile < tiles; tile++) {
                    yy = y;
                    uu = u;
                    vv = v;
                    for (k = 0; k < 4; k++) {
                        fn_8003BD78(out, yy, uu, vv, &alpha);
                        yy += ystride;
                        uu += cstride;
                        vv += cstride;
                        out += 8;
                    }
                    out += 0x20;
                    y += 4;
                    u += 4;
                    v += 4;
                }
                y += ystride3;
                u += cstride3;
                v += cstride3;
            }
        } else if (vsub == 0) {
            for (row = 0; row < (dec->unk_7A8 >> 2); row++) {
                for (tile = 0; tile < tiles; tile++) {
                    yy = y;
                    uu = u;
                    vv = v;
                    for (k = 0; k < 4; k++) {
                        fn_8003BCE4(out, yy, uu, vv, &alpha);
                        yy += ystride;
                        uu += cstride;
                        vv += cstride;
                        out += 8;
                    }
                    out += 0x20;
                    y += 4;
                    u += 2;
                    v += 2;
                }
                y += ystride3;
                u += cstride3;
                v += cstride3;
            }
        } else {
            for (row = 0; row < (dec->unk_7A8 >> 2); row++) {
                for (tile = 0; tile < tiles; tile++) {
                    yy = y;
                    uu = u;
                    vv = v;
                    for (k = 0; k < 2; k++) {
                        fn_8003BCE4(out, yy, uu, vv, &alpha);
                        yy += ystride;
                        out += 8;
                        fn_8003BCE4(out, yy, uu, vv, &alpha);
                        yy += ystride;
                        uu += cstride;
                        vv += cstride;
                        out += 8;
                    }
                    out += 0x20;
                    y += 4;
                    u += 2;
                    v += 2;
                }
                y += ystride3;
                u += cstride;
                v += cstride;
            }
        }
    }
    PPCMtmmcr1(0);
    PPCMtmmcr0(0);
    lbl_801789C0[5].count++;
    lbl_801789C0[5].t0_end = PPCMfpmc4();
    lbl_801789C0[5].t1_end = PPCMfpmc3();
    lbl_801789C0[5].t2_end = PPCMfpmc2();
    lbl_801789C0[5].t3_end = PPCMfpmc1();
    {
        u32 d = lbl_801789C0[5].t0_end - lbl_801789C0[5].t0_start;
        u32 max = lbl_801789C0[5].t0_max;
        if (d > max) {
            max = d;
        }
        lbl_801789C0[5].t0_max = max;
    }
    lbl_801789C0[5].t0_total += lbl_801789C0[5].t0_end - lbl_801789C0[5].t0_start;
    lbl_801789C0[5].t1_total += lbl_801789C0[5].t1_end - lbl_801789C0[5].t1_start;
    lbl_801789C0[5].t2_total += lbl_801789C0[5].t2_end - lbl_801789C0[5].t2_start;
    lbl_801789C0[5].t3_total += lbl_801789C0[5].t3_end - lbl_801789C0[5].t3_start;
    PPCMtmmcr0(0x8B);
    PPCMtmmcr1(0x78400000);
    PPCMtmmcr1(0);
    PPCMtmmcr0(0);
    lbl_801789C0[2].t0_start = PPCMfpmc4();
    lbl_801789C0[2].t1_start = PPCMfpmc3();
    lbl_801789C0[2].t2_start = PPCMfpmc2();
    lbl_801789C0[2].t3_start = PPCMfpmc1();
    PPCMtmmcr0(0x8B);
    PPCMtmmcr1(0x78400000);
    DCStoreRange(dst, GXGetTexBufferSize(dec->unk_408, dec->unk_40A, 6, 0, 0));
    PPCMtmmcr1(0);
    PPCMtmmcr0(0);
    lbl_801789C0[2].count++;
    lbl_801789C0[2].t0_end = PPCMfpmc4();
    lbl_801789C0[2].t1_end = PPCMfpmc3();
    lbl_801789C0[2].t2_end = PPCMfpmc2();
    lbl_801789C0[2].t3_end = PPCMfpmc1();
    {
        u32 d = lbl_801789C0[2].t0_end - lbl_801789C0[2].t0_start;
        u32 max = lbl_801789C0[2].t0_max;
        if (d > max) {
            max = d;
        }
        lbl_801789C0[2].t0_max = max;
    }
    lbl_801789C0[2].t0_total += lbl_801789C0[2].t0_end - lbl_801789C0[2].t0_start;
    lbl_801789C0[2].t1_total += lbl_801789C0[2].t1_end - lbl_801789C0[2].t1_start;
    lbl_801789C0[2].t2_total += lbl_801789C0[2].t2_end - lbl_801789C0[2].t2_start;
    lbl_801789C0[2].t3_total += lbl_801789C0[2].t3_end - lbl_801789C0[2].t3_start;
    PPCMtmmcr0(0x8B);
    PPCMtmmcr1(0x78400000);
    gqr_put2(dec->gqr2);
    gqr_put5(dec->gqr5);
    gqr_put6(dec->gqr6);
    gqr_put7(dec->gqr7);
}

ProfRec lbl_801789C0[10];

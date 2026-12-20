#include "version.h"
#include "msl/string.h"
#include "types.h"
#include <dolphin/os.h>
#include "dolphin/os/OSReset.h"
#include "dolphin/os/OSRtc.h"
#include "dolphin/os/OSThread.h"
#include "sdk_addresses.h"

typedef struct OSResetQueue {
    OSResetFunctionInfo *first;
    OSResetFunctionInfo *last;
} OSResetQueue;

static OSResetQueue ResetFunctionQueue;
#if VERSION == VERSION_PAL
static u32 bootThisDol;
#define KEEP_CALIBRATION(reset) ((reset) == 2 || ((reset) == 0 && bootThisDol))
#else
#define KEEP_CALIBRATION(reset) ((reset) == 2)
#endif

void OSRegisterResetFunction(OSResetFunctionInfo *func) {
    OSResetFunctionInfo *tmp;
    OSResetFunctionInfo *iter;
    for (iter = ResetFunctionQueue.first; iter && iter->priority <= func->priority;
         iter = iter->next)
        ;
    if (iter == ((void *)0)) {
        tmp = ResetFunctionQueue.last;
        if (tmp == ((void *)0)) {
            ResetFunctionQueue.first = func;
        } else {
            tmp->next = func;
        }
        func->prev = tmp;
        func->next = ((void *)0);
        ResetFunctionQueue.last = func;
        return;
    }
    func->next = iter;
    tmp = iter->prev;
    iter->prev = func;
    func->prev = tmp;
    if (tmp == ((void *)0)) {
        ResetFunctionQueue.first = func;
        return;
    }
    tmp->next = func;
}

/* Dolphin SDK os/OSReset.c: Reset is a CodeWarrior asm function in the original. It sets
 * HID0[ICFI] and syncs, waits on the time base, then writes the reset code to the processor
 * interface reset register and spins; the forward branches pull each stage into the
 * instruction cache before it runs. No compiler frame. */
static asm void Reset(register s32 resetCode) {
    nofralloc
    b prefetch_wait
flush:
    mfspr r8, HID0
    ori r8, r8, 0x8
    mtspr HID0, r8
    isync
    sync
    nop
    b wait
prefetch_wait:
    b prefetch_reset
wait:
    mftb r5, 268
wait_loop:
    mftb r6, 268
    subf r7, r5, r6
    cmplwi r7, 0x1124
    blt wait_loop
    nop
    b reset
prefetch_reset:
    b prefetch_spin
reset:
    lis r8, 0xcc00
    ori r8, r8, 0x3000
    li r4, 0x3
    stw r4, 0x24(r8)
    stw resetCode, 0x24(r8)
    nop
    b spin
prefetch_spin:
    b start
spin:
    nop
    b spin
start:
    b flush
}


/* Keep the reset path's linker relocation rather than the absolute declaration in hw_regs.h. */
extern vu16 __VIRegs[59];
extern void ICFlashInvalidate(void);

void __OSDoHotReset(s32 reset_code) {
    OSDisableInterrupts();
    __VIRegs[1] = 0;
    ICFlashInvalidate();
    Reset(reset_code << 3);
}

#define RESET_CACHED(offset) ((void *)(FZGX_ADDR_OS_THREAD_QUEUE - 0xdc + (offset)))

extern BOOL __PADDisableRecalibration(BOOL);
extern OSSram *__OSLockSram(void);
extern int OSEnableScheduler(void);
extern u32 LCDisable(void);
extern u32 OSDisableScheduler(void);
extern BOOL __OSSyncSram(void);
extern void OSCancelThread(OSThread *);
extern void __OSReboot(u32, u32);
extern void __OSStopAudioSystem(void);
extern void __OSUnlockSram(u32);
extern vu32 OS_CURRENT_CONTEXT[];
extern vu32 OS_THREAD_QUEUE[];
extern vu32 __OSBI2Pointer[];
extern vu32 __OSModuleInfoList[];

static inline BOOL CallResetFunctions(BOOL final) {
    OSResetFunctionInfo *info;
    s32 v2;
    info = ResetFunctionQueue.first;
    v2 = 0;
    while (info != 0 && !v2) {
        v2 |= !info->func(final);
        info = info->next;
    }
    v2 |= !__OSSyncSram();
    if (v2) {
        return FALSE;
    }
    return TRUE;
}

static inline void KillThreads(void) {
    OSThread *v8;
    OSThread *v9;
    v8 = *(OSThread **)RESET_CACHED(0xdc);
    while (v8 != 0) {
        v9 = *(OSThread **)((u8 *)v8 + 764);
        switch (*(u16 *)((u8 *)v8 + 712)) {
        case 1:
        case 4:
            OSCancelThread(v8);
            break;
        }
        v8 = v9;
    }
}

void OSResetSystem(int arg0, u32 arg1, int arg2) {
    /* LOST CODE (docs/LOST_CODE.md; owner ruling C81, docs/DEVICE_DECISIONS.md): an unrecovered construct of this
     * SDK revision is gone from the source. Only the 16 bytes it gave the frame are left; the other SDK decomps
     * keep the same stand-in (ac/sms 16 bytes, tww/mkdd/pikmin2/bfbb/mp4 12, sa2b/pikmin gated on
     * OS_BUILD_VERSION >= 20011002, the revision that added real code here).
     * STRIPPED-FUNCTION STAND-IN, not original code: an unread 16-byte array that only
     * reserves frame space (GC/1.2.5n gives an unreferenced local array a home). Counted apart from the
     * compiler-diff devices with the other stand-ins (C81); replaced when the construct is recovered. Retail's frame
     * is 64 bytes; without it 48 (14 rows: stwu/stmw/lmw offsets). Tried: dead result locals
     * of OSDisableInterrupts (rc, rc2), u32[3], GC/1.2.5 and GC/1.1 without it: all 14 rows.
     * The CC0 SDK decomps pad this same function (sms char[0x10], tww/mkdd u32[3]); the
     * original's 16 bytes are not known. The old qualifier on it was not needed and is dropped.
     * Round 13: any unread object of 13-16 bytes (u32[4], an OSSram) gives 64, 8-12 bytes 56. A
     * dead result of an INLINED call owns a home under 1.2.5n (`rc = CallResetFunctions(1);`
     * alone: 56), but no combination of such results reaches 64 (both CallResetFunctions sites,
     * BOOL/u8/s32/u32 results: 56); inline-internal result copies, done/ternary returns,
     * __OSDoHotReset called and auto-inlined, non-inline helpers: 48. */
    u8 resetWork[16];
    BOOL v0;
    OSSram *t5;
    OSDisableScheduler();
    __OSStopAudioSystem();
    if (KEEP_CALIBRATION(arg0)) {
        v0 = __PADDisableRecalibration(1);
    }
    while (!CallResetFunctions(0)) {}
    if (arg0 == 1 && arg2 != 0) {
        t5 = __OSLockSram();
        t5->flags |= 64;
        __OSUnlockSram(1);
        while (!__OSSyncSram()) {}
    }
    OSDisableInterrupts();
    CallResetFunctions(1);
    LCDisable();
    if (arg0 == 1) {
        OSDisableInterrupts();
        __VIRegs[1] = 0;
        ICFlashInvalidate();
        Reset(arg1 << 3);
    } else if (arg0 == 0) {
#if VERSION == VERSION_PAL
        if ((*(u32 *)RESET_CACHED(0x30ec) = bootThisDol) != 0) {
            __PADDisableRecalibration(v0);
        }
#endif
        KillThreads();
        OSEnableScheduler();
        __OSReboot(arg1, arg2);
    }
    KillThreads();
    memset(RESET_CACHED(0x40), 0, 140);
    memset(RESET_CACHED(0xd4), 0, 20);
    memset(RESET_CACHED(0xf4), 0, 4);
    memset(RESET_CACHED(0x3000), 0, 192);
    memset(RESET_CACHED(0x30c8), 0, 12);
    memset(RESET_CACHED(0x30e2), 0, 1);
    __PADDisableRecalibration(v0);
}

typedef struct Unk {
    u8 pad[0x24];
    u32 resetCode;
} Unk;

// Hardware or OS state can change asynchronously.
volatile u8
    DAT_800030e2 : FZGX_ADDR_DAT_800030e2; // fzgx-allow: S2 SDK asynchronous state

// Hardware or OS state can change asynchronously.
volatile Unk
    DAT_cc003000 : FZGX_ADDR_DAT_cc003000; // fzgx-allow: S2 SDK asynchronous state

u32 OSGetResetCode(void) {
    if (DAT_800030e2 != 0) {
        return 0x80000000;
    }
    return ((DAT_cc003000.resetCode & ~7) >> 3);
}

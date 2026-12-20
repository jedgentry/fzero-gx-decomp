#include <dolphin/dvd.h>
#include <dolphin/os.h>
#include <dolphin/os/OSRtc.h>

static u32 ErrorTable[] = {
    0x00000000, 0x00023A00, 0x00062800, 0x00030200, 0x00031100, 0x00052000,
    0x00052001, 0x00052100, 0x00052400, 0x00052401, 0x00052402, 0x000B5A01,
    0x00056300, 0x00020401, 0x00020400, 0x00040800, 0x00100007, 0x00000000,
};

OSSramEx *__OSLockSramEx(void);
BOOL __OSUnlockSramEx(BOOL commit);

u8 ErrorCode2Num(u32 errorCode) {
    u32 i;

    for (i = 0; i < sizeof(ErrorTable) / sizeof(ErrorTable[0]); i++) {
        if (errorCode == ErrorTable[i]) {
            ASSERT(i < 29);
            return (u8)i;
        }
    }
    if (errorCode >= 0x00100000 && errorCode <= 0x00100008) {
        return 17;
    }
    return 29;
}

/* The SDK's Convert step (the tww, tp and ac copies of dvderror.c have it, with the assertion above).
 * -inline auto inlines Convert into __DVDStoreErrorCode but not the ErrorCode2Num call nested in it, which is
 * retail's code; with the two steps written as one function ErrorCode2Num was inlined (122 differing lines). */
static u8 Convert(u32 error) {
    u32 status;
    u32 errorCode;
    u8 errorNum;

    if (error == 0x01234567) {
        return 255;
    } else if (error == 0x01234568) {
        return 254;
    }
    status = error >> 24;
    errorCode = error & 0x00FFFFFF;
    errorNum = ErrorCode2Num(errorCode);
    if (status >= 6) {
        status = 6;
    }
    return (u8)(status * 30 + errorNum);
}

void __DVDStoreErrorCode(u32 error) {
    OSSramEx *sram;
    u8 num;

    num = Convert(error);
    sram = __OSLockSramEx();
    sram->dvdErrorCode = num;
    __OSUnlockSramEx(TRUE);
}

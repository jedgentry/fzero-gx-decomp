/* WARNING: compiler-diff device, not original code: this unit adds -inline deferred to the dol/adx flag set
 * (config/GFZE01/units.json). Deferred code generation changes the order in which the functions and the .bss
 * objects come out; no call is inlined differently. Without it 188 lines of the object differ. No other adx
 * unit needs it, and no CC0/MIT config builds CRI ADX per file to compare (2026-12-20). The original file may have
 * been written in the order deferred output implies; that order is not known, so the flag stays marked. */
#include "types.h"
#include "msl/string.h"
#include "dol/adx_fs.h"

extern void ADXF_CloseAll(void);
/* GC/1.3.2 under -inline deferred lays these out in reverse definition order: the reference count
 * first, the handle table last. */
ADXFFile lbl_80186B68[16];
u32 lbl_80186768[256];
s32 lbl_80186764;
ADXFCommandRecord lbl_80186664[16];
u16 lbl_80186644[16];
s32 lbl_80186640;
s32 lbl_8018663C;
s32 lbl_80186638;
s32 lbl_80186634;
s32 lbl_80186630;

/* CRI build stamp: volatile keeps the pointer and its string in the image (ADXF_Init reads it). */
const char *const volatile lbl_80091250 = "\nADXF/GC Ver.7.07 Build:May  9 2003 17:10:05\n";

void ADXF_Init(void) {
    lbl_80091250;
    if (lbl_80186630 == 0) {
        memset(lbl_80186B68, 0, sizeof(lbl_80186B68));
        memset(lbl_80186768, 0, sizeof(lbl_80186768));
        memset(lbl_80186664, 0xff, sizeof(lbl_80186664));
        memset(lbl_80186644, 0, sizeof(lbl_80186644));
        lbl_80186640 = 0;
        lbl_80186764 = 0;
        lbl_8018663C = 0;
        lbl_80186638 = 0;
        lbl_80186634 = -1;
    }
    lbl_80186630++;
}

void ADXF_Finish(void) {
    if (--lbl_80186630 == 0) {
        ADXF_CloseAll();
        lbl_80186634 = -1;
        lbl_80186638 = 0;
        lbl_8018663C = 0;
        lbl_80186764 = 0;
        lbl_80186640 = 0;
        memset(lbl_80186644, 0, sizeof(lbl_80186644));
        memset(lbl_80186664, 0xff, sizeof(lbl_80186664));
        memset(lbl_80186768, 0, sizeof(lbl_80186768));
        memset(lbl_80186B68, 0, sizeof(lbl_80186B68));
    }
}

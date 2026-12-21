#include "types.h"
#include "msl/string.h"
#include "dol/adx_fs.h"

extern void ADXF_CloseAll(void);

s32 lbl_80186630;
s32 lbl_80186634;
s32 lbl_80186638;
s32 lbl_8018663C;
s32 lbl_80186640;
u16 lbl_80186644[16];
ADXFCommandRecord lbl_80186664[16];
s32 lbl_80186764;
u32 lbl_80186768[256];
ADXFFile lbl_80186B68[16];

/* CRI build stamp: volatile keeps the pointer and its string in the image (ADXF_Init reads it). */
const char *const volatile lbl_80091250 = "\nADXF/GC Ver.7.07 Build:May  9 2003 17:10:05\n";

/* LOST CODE (docs/LOST_CODE.md): this game does not call ADXF_GetNumCmd, so the link dropped it; only the order
 * its first references gave the work areas in .bss is left.
 * STRIPPED-FUNCTION STAND-IN, not original code: the name and body follow the MK Deception decomp (CC0, ADX 7.17;
 * GX has ADX 7.07), which has it first in this file, transcribed with our names (provenance:
 * state/sdkimports/stripped.json). Our link strips it as the original link did. */
s32 ADXF_GetNumCmd(s32 *calls) {
    s32 index;
    s32 total;

    if (lbl_80186630 == 0) {
        return 0;
    }
    lbl_80186634 = -1;
    lbl_80186638 = 0;
    lbl_8018663C = 0;
    lbl_80186640 = 0;
    total = 0;
    for (index = 0; index < 8; index++) {
        calls[index] = lbl_80186644[index];
        total += lbl_80186664[index].command;
    }
    lbl_80186764 = 0;
    lbl_80186768[0] = (u32)lbl_80186B68;
    return total;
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

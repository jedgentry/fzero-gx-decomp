/* Build setting: arc.c is its own SDK library (arc.a), built with GC/1.2.5 -char unsigned (config/GFZE01/units.json)
 * where the other SDK libraries are GC/1.2.5n with plain char. Evidence for both at library level: sms and mp4 build
 * some SDK libraries (mtx, thp) with the unpatched GC/1.2.5 (`DolphinLibUnpatched`), and tp builds its SDK, arc.c
 * included, with -char unsigned. Measured: under GC/1.2.5n 24 lines differ; with plain char 4 (the two `*src != 0`
 * tests in myStrncpy compile to extsb. instead of cmplwi). Spelling src as `const u8 *` gives retail too, but needs a
 * cast at the call. REVIEW NOTE: no other decomp builds this exact file with this compiler; see PROPOSALS (lane D2). */
#include "dolphin/arc.h"
#include "dolphin/os/OSError.h"

struct ARCHeader {
    u32 magic;
    u32 data_offset;
    u32 unk_8;
    u32 table_offset;
};

typedef struct ARCEntry {
    u32 isDirAndStringOff;
    u32 parentOrPosition;
    u32 nextEntryOrLength;
} ARCEntry;

extern s32 tolower(s32);

s32 ARCConvertPathToEntrynum(ARCHandle *arg0, u8 *p);
BOOL ARCGetCurrentDir(ARCHandle *handle, char *path, u32 maxlen);

s32 ARCInitHandle(ARCHeader *src, ARCHandle *dst) {
    u8 *data;
    if (src->magic != 0x55AA382D) {
        OSPanic("arc.c", 0x3b, "ARCInitHandle: bad archive format");
    }

    dst->archiveStartAddr = src;
    data = (u8 *)src + src->data_offset;
    dst->FSTStart = data;
    dst->fileStart = (u8 *)src + src->table_offset;
    dst->entryNum = ((u32 *)data)[2];
    dst->FSTStringStart = (char *)(data + dst->entryNum * 0xc);
    dst->FSTLength = src->unk_8;
    dst->currDir = 0;
    return 1;
}

s32 ARCOpen(ARCHandle *arg0, const char *arg1, ARCFileInfo *arg2) {
    ARCEntry *entries;
    s32 idx;
    char buf[0x80];
    entries = (ARCEntry *)arg0->FSTStart;
    idx = ARCConvertPathToEntrynum(arg0, (u8 *)arg1);
    if (idx < 0) {
        ARCGetCurrentDir(arg0, buf, 0x80);
        OSReport("Warning: ARCOpen(): file '%s' was not found under %s in the archive.\n", arg1, buf);
        return 0;
    }
    if (idx < 0 || ((entries[idx].isDirAndStringOff & 0xFF000000) == 0 ? 0 : 1)) {
        return 0;
    }
    arg2->handle = arg0;
    arg2->startOffset = entries[idx].parentOrPosition;
    arg2->length = entries[idx].nextEntryOrLength;
    return 1;
}

#define entryIsDir(i) (((FSTEntries[i].isDirAndStringOff & 0xff000000) == 0) ? FALSE : TRUE)
#define stringOff(i) (FSTEntries[i].isDirAndStringOff & ~0xff000000)
#define parentDir(i) (FSTEntries[i].parentOrPosition)
#define nextDir(i) (FSTEntries[i].nextEntryOrLength)

/* REVIEW NOTE: derived from our own dvdfs.c DVDConvertPathToEntrynum, the same SDK path walk over
 * the archive's FST (inline isSame, one goto out of the search loop). The walk there keeps
 * origPathPtr for the OSPanic of its 8.3 name check; this walk has no such check, so origPathPtr is
 * left unread here. Without it the frame is 8 bytes short (10 rows). */
static inline BOOL isSame(u8 *path, u8 *string) {
    while (*string != '\0') {
        if (tolower(*path++) != tolower(*string++)) {
            return FALSE;
        }
    }
    if ((*path == '/') || (*path == '\0')) {
        return TRUE;
    }
    return FALSE;
}

s32 ARCConvertPathToEntrynum(ARCHandle *handle, u8 *pathPtr) {
    u8 *ptr;
    u8 *stringPtr;
    BOOL isDir;
    u32 length;
    u32 dirLookAt;
    u32 i;
    u8 *origPathPtr = pathPtr;
    ARCEntry *FSTEntries;

    dirLookAt = handle->currDir;
    FSTEntries = (ARCEntry *)handle->FSTStart;
    while (1) {
        if (*pathPtr == '\0') {
            return (s32)dirLookAt;
        } else if (*pathPtr == '/') {
            dirLookAt = 0;
            pathPtr++;
            continue;
        } else if (*pathPtr == '.') {
            if (*(pathPtr + 1) == '.') {
                if (*(pathPtr + 2) == '/') {
                    dirLookAt = parentDir(dirLookAt);
                    pathPtr += 3;
                    continue;
                } else if (*(pathPtr + 2) == '\0') {
                    return (s32)parentDir(dirLookAt);
                }
            } else if (*(pathPtr + 1) == '/') {
                pathPtr += 2;
                continue;
            } else if (*(pathPtr + 1) == '\0') {
                return (s32)dirLookAt;
            }
        }
        for (ptr = pathPtr; (*ptr != '\0') && (*ptr != '/'); ptr++)
            ;
        isDir = (*ptr == '\0') ? FALSE : TRUE;
        length = (u32)(ptr - pathPtr);
        ptr = pathPtr;
        for (i = dirLookAt + 1; i < nextDir(dirLookAt); i = entryIsDir(i) ? nextDir(i) : (i + 1)) {
            if ((entryIsDir(i) == FALSE) && (isDir == TRUE)) {
                continue;
            }
            stringPtr = (u8 *)(handle->FSTStringStart + stringOff(i));
            if (isSame(ptr, stringPtr) == TRUE) {
                goto next_hier; // fzgx-allow: S1 the SDK path walk leaves the search loop this way (as dvdfs.c)
            }
        }
        return -1;
    next_hier:
        if (!isDir) {
            return (s32)i;
        }
        dirLookAt = i;
        pathPtr += length + 1;
    }
}


static inline u32 myStrncpy(char *dest, char *src, u32 maxlen) {
    u32 i = maxlen;

    while ((i > 0) && (*src != 0)) {
        *dest++ = *src++;
        i--;
    }
    return (maxlen - i);
}

u32 ARCEntryToPath(ARCHandle *handle, u32 entry, char *path, u32 maxlen) {
    char *name;
    u32 loc;
    ARCEntry *FSTEntries;

    FSTEntries = (ARCEntry *)handle->FSTStart;

    if (entry == 0) {
        return 0;
    }

    name = handle->FSTStringStart + stringOff(entry);
    loc = ARCEntryToPath(handle, parentDir(entry), path, maxlen);

    if (loc == maxlen) {
        return loc;
    }

    *(path + loc++) = '/';
    loc += myStrncpy(path + loc, name, maxlen - loc);
    return loc;
}

static inline BOOL ARCConvertEntrynumToPath(ARCHandle *handle, s32 entrynum, char *path, u32 maxlen) {
    u32 loc;
    ARCEntry *FSTEntries;

    FSTEntries = (ARCEntry *)handle->FSTStart;
    loc = ARCEntryToPath(handle, entrynum, path, maxlen);

    if (loc == maxlen) {
        path[maxlen - 1] = '\0';
        return FALSE;
    }

    if (entryIsDir(entrynum)) {
        if (loc == maxlen - 1) {
            path[loc] = '\0';
            return FALSE;
        }
        path[loc++] = '/';
    }

    path[loc] = '\0';
    return TRUE;
}

BOOL ARCGetCurrentDir(ARCHandle *handle, char *path, u32 maxlen) {
    return ARCConvertEntrynumToPath(handle, handle->currDir, path, maxlen);
}

void *ARCGetStartAddrInMem(ARCFileInfo *arg0) {
    return (u8 *)arg0->handle->archiveStartAddr + arg0->startOffset;
}

u32 ARCGetLength(ARCFileInfo *data) {
    return data->length;
}

s32 ARCChangeDir(ARCHandle *data, const char *dirName) {
    s32 idx = ARCConvertPathToEntrynum(data, (u8 *)dirName);
    ARCEntry *tbl = (ARCEntry *)data->FSTStart;

    if (idx < 0 || ((tbl[idx].isDirAndStringOff & 0xFF000000) == 0 ? 0 : 1) == 0) {
        return 0;
    }
    data->currDir = idx;
    return 1;
}

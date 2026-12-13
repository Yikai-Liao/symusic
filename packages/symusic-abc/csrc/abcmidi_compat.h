#ifndef SYMUSIC_ABC_ABCMIDI_COMPAT_H
#define SYMUSIC_ABC_ABCMIDI_COMPAT_H

/*
 * Pre-include every standard C header that unmodified 3rdparty/abcmidi/*.c
 * uses BEFORE remapping stdio symbols, so later #include <stdio.h> inside
 * upstream sources is a no-op and never collides with our macro overlay.
 */
#include <ctype.h>
#include <limits.h>
#include <math.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if !defined(_WIN32)
#include <strings.h>
#endif

#ifdef _MSC_VER
#if !defined(_WIN32)
static inline int abcmidi_overlay_stricmp(const char* lhs, const char* rhs) {
    return strcasecmp(lhs, rhs);
}

static inline int abcmidi_overlay_strnicmp(const char* lhs, const char* rhs, size_t count) {
    return strncasecmp(lhs, rhs, count);
}

#define _stricmp abcmidi_overlay_stricmp
#define _strnicmp abcmidi_overlay_strnicmp
#endif

#ifndef ANSILIBS
#define ANSILIBS 1
#endif

#ifndef _CRT_SECURE_NO_WARNINGS
#define _CRT_SECURE_NO_WARNINGS 1
#endif

#ifndef strcasecmp
#define strcasecmp _stricmp
#endif

#ifndef strncasecmp
#define strncasecmp _strnicmp
#endif

/*
 * Upstream uses old _MSC_VER branches that force K&R declarations and
 * obsolete CRT aliases. Hide _MSC_VER from the included translation unit
 * and provide the small compatibility surface from this overlay instead.
 */
#undef _MSC_VER
#endif

#include "memfs.h"

/*
 * Compile-time stdio overlay: remap the 11 stdio calls abcmidi uses,
 * plus FILE, stdin/stdout/stderr, exit, and main onto the in-memory VFS.
 */
#undef FILE
#define FILE AbcmidiMemFile

#undef stdin
#undef stdout
#undef stderr
#define stdin (abcmidi_mem_stdin())
#define stdout (abcmidi_mem_stdout())
#define stderr (abcmidi_mem_stderr())

#undef fopen
#undef fclose
#undef fseek
#undef ftell
#undef feof
#undef getc
#undef putc
#undef fgets
#undef fscanf
#undef fprintf
#undef printf
#undef exit
#undef main

#define fopen abcmidi_mem_fopen
#define fclose abcmidi_mem_fclose
#define fseek abcmidi_mem_fseek
#define ftell abcmidi_mem_ftell
#define feof abcmidi_mem_feof
#define getc abcmidi_mem_getc
#define putc abcmidi_mem_putc
#define fgets abcmidi_mem_fgets
#define fscanf abcmidi_mem_fscanf
#define fprintf abcmidi_mem_fprintf
#define printf abcmidi_mem_printf
#define exit abcmidi_mem_exit
#define main abcmidi_real_main

#endif /* SYMUSIC_ABC_ABCMIDI_COMPAT_H */

/* host_names.c: a file's name between SDL's UTF-8 and the system's code page (host_names.h says why). */
#include "host_names.h"
#include <SDL.h>
#include <stdio.h>
#ifdef _WIN32
#include <windows.h>

/* WIDE in the system's code page; 0 when it has no letter for one of WIDE's, or OUT is too small. */
static int narrow(char *out, size_t size, const wchar_t *wide)
{
    if (GetACP() == CP_UTF8) return WideCharToMultiByte(CP_UTF8, 0, wide, -1, out, (int)size, NULL, NULL) > 0;
    BOOL lost = FALSE;
    return WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, wide, -1, out, (int)size, NULL, &lost) > 0 && !lost;
}
#endif

void host_from_utf8(char *out, size_t size, const char *utf8)
{
#ifdef _WIN32
    wchar_t wide[1024], brief[1024];
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8, -1, wide, 1024) > 0) {
        if (narrow(out, size, wide)) return;
        /* (a letter the code page has none for: Windows' short name for the folder, where the drive keeps one) */
        DWORD n = GetShortPathNameW(wide, brief, 1024);
        if (n && n < 1024 && narrow(out, size, brief)) return;
    }
#endif
    snprintf(out, size, "%s", utf8);
}

char *host_to_utf8(const char *name)
{
#ifdef _WIN32
    wchar_t wide[1024];
    char utf8[3072];
    if (MultiByteToWideChar(CP_ACP, 0, name, -1, wide, 1024) > 0
        && WideCharToMultiByte(CP_UTF8, 0, wide, -1, utf8, sizeof utf8, NULL, NULL) > 0) return SDL_strdup(utf8);
#endif
    return SDL_strdup(name);
}

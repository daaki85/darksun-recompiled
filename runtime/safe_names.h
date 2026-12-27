/*
 * safe_names.h - which names stand for something other than a file of that name.
 *
 * Windows opens NUL, CON, COM1 and the like as devices in any folder and with any extension (CON.SAV is the
 * console), and takes a colon for a drive or a file's stream. DOS had the same devices, so no file of the games
 * is called so. A name from a game's call (dos.c) or from a CD image (iso.c) that is one is no file, on Linux too:
 * both systems answer alike.
 */
#ifndef DS_SAFE_NAMES_H
#define DS_SAFE_NAMES_H
#include <string.h>
#include <strings.h>

static inline int device_name(const char *name)
{
    static const char *const devices[] = { "CON", "PRN", "AUX", "NUL", "CLOCK$", "CONIN$", "CONOUT$" };
    size_t n = strcspn(name, ".:");                     /* (the extension makes no difference, nor spaces before it) */
    while (n && name[n - 1] == ' ') n--;
    for (size_t i = 0; i < sizeof devices / sizeof *devices; i++)
        if (strlen(devices[i]) == n && !strncasecmp(name, devices[i], n)) return 1;
    return n == 4 && (!strncasecmp(name, "COM", 3) || !strncasecmp(name, "LPT", 3)) && name[3] >= '1' && name[3] <= '9';
}

#endif

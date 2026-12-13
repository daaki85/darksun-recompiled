/* win_quote.h: one argument of a Windows command line, in quotes (build.c's command for the builder).
 *
 * The C runtime that splits a command line reads a backslash before a quote as escaping the quote,
 * so the backslashes that end ARG are doubled: a folder given as C:\Games\Dark Sun\ would otherwise
 * swallow its closing quote and take the arguments after it into its own. (A path holds no quote of
 * its own, and a backslash elsewhere in it is read as it stands.) Returns the length, as snprintf. */
#ifndef WIN_QUOTE_H
#define WIN_QUOTE_H
#include <stdio.h>
#include <string.h>

static inline int win_quote(char *out, size_t size, const char *arg)
{
    size_t len = strlen(arg), tail = 0;
    while (tail < len && arg[len - 1 - tail] == '\\') tail++;
    return snprintf(out, size, "\"%s%.*s\"", arg, (int)tail, arg + len - tail);
}
#endif

/* The picker's line that a newer Dark Sun Recompiled is out (new_release.c). */
#ifndef DS_NEW_RELEASE_H
#define DS_NEW_RELEASE_H

/* Number of bytes in one valid version, excluding its line ending, or zero. */
int release_version_length(const char *s, int length);

/* Ask GitHub for the newest release's number, in a program of its own (tools/release_check.py) that nothing waits for.
 * PYTHON, SCRIPT: the release's own; MINE: this release's version. */
void new_release_ask(const char *python, const char *script, const char *mine);
const char *new_release_known(void);   /* the newer version, "0.3.2", once the answer is there; else NULL. Never waits */
void new_release_forget(void);         /* no answer wanted any more: the program asking is ended */
int new_release_open(void);            /* its page in the player's browser; 0: no browser started */

#define NEW_RELEASE_PAGE "https://github.com/daaki85/darksun-recompiled/releases/latest"

#endif

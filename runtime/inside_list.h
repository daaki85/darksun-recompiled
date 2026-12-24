/*
 * inside_list.h - inside.txt written: the addresses in the middle of a function a run was sent to
 * (runtime/dispatch.c), for the next build. Apart from dispatch.c for its test (tests/inside_list.c).
 */
#ifndef INSIDE_LIST_H
#define INSIDE_LIST_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define NINSIDE 64
#define NCHAIN 16

/* The N addresses AT the list at PATH hasn't yet, each with its CHAIN (0-ended), added to its end. The list saved with
 * the program is longer than one run's notes: written again from a table of NINSIDE lines it was cut to 64 (2026-12-24). */
static void inside_list_add(const char *path, const unsigned *at, unsigned chain[][NCHAIN], int n)
{
    char have[NINSIDE] = {0}, last = '\n', line[256];
    FILE *f = fopen(path, "r");
    if (f) {
        while (fgets(line, sizeof line, f)) {
            unsigned there = last == '\n' ? (unsigned)strtoul(line, NULL, 16) : 0;   /* (else the rest of a long line) */
            for (int i = 0; there && i < n; i++) if (at[i] == there) have[i] = 1;
            last = line[strlen(line) - 1];
        }
        fclose(f);
    }
    if (!(f = fopen(path, "a"))) return;
    if (last != '\n') fputc('\n', f);
    for (int i = 0; i < n; i++) {
        if (have[i]) continue;
        fprintf(f, "%05X", at[i]);
        for (int c = 0; c < NCHAIN && chain[i][c]; c++) fprintf(f, " %05X", chain[i][c]);
        fputc('\n', f);
    }
    fclose(f);
}
#endif

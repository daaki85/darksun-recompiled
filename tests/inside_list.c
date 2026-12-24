/* inside_list.c FILE: runtime/inside_list.h keeps every line of a long inside.txt and adds only what is new. */
#include "inside_list.h"

static int fails;
#define CHECK(what) do { if (!(what)) { printf("inside_list: %s\n", #what); fails++; } } while (0)

static int lines(const char *path, char *last, int size)
{
    char line[256]; int n = 0;
    FILE *f = fopen(path, "r");
    while (f && fgets(line, sizeof line, f)) { n++; snprintf(last, size, "%s", line); }
    if (f) fclose(f);
    return n;
}

int main(int argc, char **argv)
{
    unsigned at[NINSIDE] = {0x10005, 0x40000}, chain[NINSIDE][NCHAIN] = {{0x111}, {0x222, 0x333}};
    char last[256] = "";
    if (argc < 2) return 2;
    FILE *f = fopen(argv[1], "w");
    for (int i = 0; i < 255; i++) fprintf(f, "%05X 00A00%s", 0x10000 + i, i < 254 ? "\n" : "");   /* (no newline at its end) */
    fclose(f);
    inside_list_add(argv[1], at, chain, 2);
    CHECK(lines(argv[1], last, sizeof last) == 256);        /* 255 kept, one known, one new */
    CHECK(!strcmp(last, "40000 00222 00333\n"));
    inside_list_add(argv[1], at, chain, 2);
    CHECK(lines(argv[1], last, sizeof last) == 256);        /* nothing twice */
    remove(argv[1]);
    inside_list_add(argv[1], at, chain, 2);
    CHECK(lines(argv[1], last, sizeof last) == 2);          /* no list yet */
    return fails != 0;
}

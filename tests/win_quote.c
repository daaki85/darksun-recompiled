/* The builder's command line on Windows (build.c's run_builder): every folder must reach the
 * builder as the one argument it was, a folder that ends in a backslash too (dsun.exe --game
 * D:\Games\DarkSun\, a drive's root). split() is the Microsoft C runtime's documented rule: 2n
 * backslashes before a quote are n backslashes and the quote opens or closes; 2n+1 are n and a
 * quote of the text; a backslash before anything else stands for itself. */
#include "../runtime/win_quote.h"
#include <assert.h>

static int split(const char *cmd, char argv[][256], int max)
{
    int argc = 0;
    const char *p = cmd;
    while (*p) {
        while (*p == ' ') p++;
        if (!*p || argc == max) break;
        char *o = argv[argc++];
        int quoted = 0;
        while (*p && (quoted || *p != ' ')) {
            int slashes = 0;
            while (*p == '\\') { slashes++; p++; }
            if (*p == '"') {
                for (int i = 0; i < slashes / 2; i++) *o++ = '\\';
                if (slashes & 1) *o++ = '"'; else quoted = !quoted;
                p++;
            } else for (int i = 0; i < slashes; i++) *o++ = '\\';
            if (*p && *p != '\\' && *p != '"' && (quoted || *p != ' ')) *o++ = *p++;
        }
        *o = '\0';
    }
    return argc;
}

static void check(const char *game_dir, const char *out_dir, const char *mod_dos)
{
    char game[600], out[600], mod[600], cmd[2400], argv[12][256];
    win_quote(game, sizeof game, game_dir);
    win_quote(out, sizeof out, out_dir);
    win_quote(mod, sizeof mod, mod_dos);
    /* as run_builder composes it */
    snprintf(cmd, sizeof cmd, "\"%s\" \"%stools\\build_game.py\" %s --game %s --out %s --mod-dos %s",
             "C:\\rel\\builder\\python\\python.exe", "C:\\rel\\builder\\", "ds2", game, out, mod);
    int argc = split(cmd, argv, 12);
    if (argc != 9 || strcmp(argv[4], game_dir) || strcmp(argv[5], "--out") || strcmp(argv[6], out_dir)
        || strcmp(argv[7], "--mod-dos") || strcmp(argv[8], mod_dos)) {
        fprintf(stderr, "%s\n  read as %d arguments, --game \"%s\"\n", cmd, argc, argc > 4 ? argv[4] : "");
        assert(!"a folder did not reach the builder as its own argument");
    }
    assert(!strcmp(argv[0], "C:\\rel\\builder\\python\\python.exe") && !strcmp(argv[2], "ds2") && !strcmp(argv[3], "--game"));
}

int main(void)
{
    check("C:\\GOG Games\\Dark Sun 2", "C:\\rel\\build\\ds2", "C:\\rel\\obsidian-edition\\dos");
    check("C:\\GOG Games\\Dark Sun 2\\", "C:\\rel\\build\\ds2", "C:\\rel\\obsidian-edition\\dos");   /* ends in a backslash */
    check("D:\\", "C:\\rel\\build\\ds2", "C:\\rel\\obsidian-edition\\dos\\");                         /* a drive's root */
    check("C:\\Games\\DarkSun\\\\", "C:\\Users\\Zo\xC3\xAB B\\rel\\build\\ds2\\", "E:\\");           /* two of them */
    puts("Windows command line tests passed");
    return 0;
}

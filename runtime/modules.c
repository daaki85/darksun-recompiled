/*
 * modules.c - load a game's translated code from its module (dsmodule.h).
 *
 * build/<tag>/game.dll (game.so on Linux) is the translated code of one game, made on the
 * player's machine by tools/build_game.py. Loading it hands it the runtime's table and takes
 * back its GameDesc; the rest of the program uses that as it uses a game linked in.
 */
#include "runtime.h"
#include "dsmodule.h"
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif

void recomp_sp_check(unsigned fn, uint16_t sp0, uint16_t ss0, uint16_t bp0, CPU *cpu);
extern int g_recomp_tick_budget;

static void trace_str(const char *text) { trace("%s", text); }

static DsRuntimeApi g_api;
static void api_fill(void)
{
    if (g_api.abi) return;
    g_api.abi = DS_MODULE_ABI;
    g_api.cpu_size = (int)sizeof(CPU);
    g_api.game_size = (int)sizeof(GameDesc);
#define DS_SET(ret, name, params, args) g_api.name = name;
#define DS_VSET(name, params, args) g_api.name = name;
    DS_MODULE_FUNCS(DS_SET)
    DS_MODULE_VOIDS(DS_VSET)
#undef DS_SET
#undef DS_VSET
    g_api.trace_str = trace_str;
    g_api.drv_seg = g_drv_seg;
    g_api.tick_budget = &g_recomp_tick_budget;
    g_api.enter_ip = &recomp_enter_ip;
    extern uint32_t g_watch;
    g_api.watch = &g_watch;
    { extern uint32_t g_code_base[]; g_api.code_base = g_code_base; }
}

const char *module_file(void)
{
#ifdef _WIN32
    return "game.dll";
#else
    return "game.so";
#endif
}

static struct { const GameDesc *game; void *handle; } g_loaded[16];

const GameDesc *module_load(const char *build_dir, char *why, size_t nwhy)
{
    char path[1400];
    snprintf(path, sizeof path, "%s/%s", build_dir, module_file());
    if (why && nwhy) why[0] = 0;
    FILE *f = fopen(path, "rb");
    if (!f) { if (why) snprintf(why, nwhy, "no %s", path); return NULL; }
    fclose(f);
    api_fill();
#ifdef _WIN32
    HMODULE h = LoadLibraryA(path);
    if (!h) { if (why) snprintf(why, nwhy, "%s would not load (error %lu)", path, (unsigned long)GetLastError()); return NULL; }
    DsModuleInit init = (DsModuleInit)(void *)GetProcAddress(h, DS_MODULE_INIT);
#else
    void *h = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    if (!h) { if (why) snprintf(why, nwhy, "%s would not load (%s)", path, dlerror()); return NULL; }
    DsModuleInit init = (DsModuleInit)dlsym(h, DS_MODULE_INIT);
#endif
    const GameDesc *g = init ? init(&g_api) : NULL;
    if (!g) {
        if (why) snprintf(why, nwhy, "%s was built for another release of this program", path);
#ifdef _WIN32
        FreeLibrary(h);
#else
        dlclose(h);
#endif
        return NULL;
    }
    for (size_t i = 0; i < sizeof g_loaded / sizeof *g_loaded; i++)
        if (!g_loaded[i].game) { g_loaded[i].game = g; g_loaded[i].handle = (void *)h; break; }
    trace("[modules] %s (%s) from %s\n", g->title, g->tag, path);
    return g;
}

void module_unload(const GameDesc *g)
{
    for (size_t i = 0; i < sizeof g_loaded / sizeof *g_loaded; i++)
        if (g_loaded[i].game == g) {
#ifdef _WIN32
            FreeLibrary((HMODULE)g_loaded[i].handle);
#else
            dlclose(g_loaded[i].handle);
#endif
            g_loaded[i].game = NULL; g_loaded[i].handle = NULL;
        }
}

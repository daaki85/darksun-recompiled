/*
 * module_stubs.c - compiled into every game module (dsmodule.h), never into the program.
 *
 * The translated code calls the runtime's functions by name; here each name is a stub that
 * forwards through the table the program hands the module when it loads it. Compiled with
 * -DDS_MODULE -DDS_MODULE_GAME=<tag>_game (tools/build_game.py).
 */
#ifndef DS_MODULE
#error "module_stubs.c is compiled into a game module, with -DDS_MODULE"
#endif
#include "runtime.h"
#include "dsmodule.h"
#include <stdarg.h>

static const DsRuntimeApi *ds_rt;
int *ds_tick_budget;
uint16_t *ds_drv_seg, *ds_enter_ip;
uint32_t *ds_watch;

uint8_t ds_parity[256];                 /* PF for each byte (module_fast.h), filled at ds_module_init */

/* The memory accesses' hooked case (module_fast.h's inline ones): what cpu.h's do. */
uint8_t ds_mem_read8_slow(CPU *cpu, uint32_t a)
{
    uint8_t v;
    return ds_rt->recomp_mem_read8(cpu, a, &v) ? v : cpu->mem[a];
}
void ds_mem_write8_slow(CPU *cpu, uint32_t a, uint8_t v)
{
    if (!ds_rt->recomp_mem_write8(cpu, a, v)) cpu->mem[a] = v;
}

#define DS_STUB(ret, name, params, args) ret name params { return ds_rt->name args; }
#define DS_VSTUB(name, params, args) void name params { ds_rt->name args; }
DS_MODULE_FUNCS(DS_STUB)
DS_MODULE_VOIDS(DS_VSTUB)

void trace(const char *fmt, ...)
{
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    buf[sizeof buf - 1] = 0;
    ds_rt->trace_str(buf);
}

extern const GameDesc DS_MODULE_GAME;

#ifdef _WIN32
__declspec(dllexport)
#endif
const GameDesc *ds_module_init(const DsRuntimeApi *api)
{
    if (!api || api->abi != DS_MODULE_ABI || api->cpu_size != (int)sizeof(CPU) || api->game_size != (int)sizeof(GameDesc))
        return NULL;
    ds_rt = api;
    ds_tick_budget = api->tick_budget;
    ds_drv_seg = api->drv_seg;
    ds_enter_ip = api->enter_ip;
    ds_watch = api->watch;
    for (int i = 0; i < 256; i++) {
        int bits = 0;
        for (int k = 0; k < 8; k++) bits += (i >> k) & 1;
        ds_parity[i] = (bits & 1) ? 0 : FLAG_PF;
    }
    return &DS_MODULE_GAME;
}

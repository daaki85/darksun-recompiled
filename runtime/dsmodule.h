/*
 * dsmodule.h - a game's translated code as a module the program loads.
 *
 * A release of Dark Sun Recompiled carries none of the game: the program (dsun.exe) is the
 * runtime alone, and each game's translated code is made on the player's machine from their own
 * DSUN.EXE (tools/build_game.py) and compiled, by the TinyCC the release bundles, into a module
 * beside it: build/<tag>/game.dll (game.so on Linux). The program loads the modules it finds
 * (runtime/modules.c), and builds a missing or out-of-date one first.
 *
 * The translated code calls a few dozen things in the runtime (the doors in runtime.h: interrupts,
 * ports, dispatch, the memory hooks, the tick) and reads four of its variables. A module cannot
 * link against the program on every system, so the runtime hands it this table when it loads it,
 * and the module's own small stubs (runtime/module_stubs.c, compiled into every module) forward
 * through it. One list, below, makes both sides.
 *
 * DS_MODULE_ABI goes up whenever the table, CPU or GameDesc changes: the module then refuses to
 * start (ds_module_init returns NULL) and the program rebuilds it.
 */
#ifndef DS_MODULE_H
#define DS_MODULE_H

#define DS_MODULE_ABI 3              /* 2: GameDesc.host_panel; 3: the overlays' code names, recomp_far_heap */

/* The functions the translated code calls: X(return type, name, (parameters), (arguments)).
 * DS_MODULE_VOIDS are those that return nothing. */
#define DS_MODULE_FUNCS(X) \
    X(uint8_t,  port_in8,  (CPU *cpu, uint16_t port), (cpu, port)) \
    X(uint16_t, port_in16, (CPU *cpu, uint16_t port), (cpu, port)) \
    X(int, recomp_dispatch, (CPU *cpu, unsigned seg, unsigned off), (cpu, seg, off)) \
    X(int, recomp_mem_read8,  (CPU *cpu, uint32_t addr, uint8_t *out), (cpu, addr, out)) \
    X(int, recomp_mem_write8, (CPU *cpu, uint32_t addr, uint8_t val), (cpu, addr, val)) \
    X(int, recomp_real_return_push, (unsigned lin), (lin)) \
    X(int, recomp_real_return_is, (unsigned seg, unsigned off), (seg, off)) \
    X(int, recomp_far_heap, (CPU *cpu, int kind), (cpu, kind))
#define DS_MODULE_VOIDS(X) \
    X(int_handler, (CPU *cpu, int vec), (cpu, vec)) \
    X(dos_int21,   (CPU *cpu), (cpu)) \
    X(bios_int10,  (CPU *cpu), (cpu)) \
    X(bios_int16,  (CPU *cpu), (cpu)) \
    X(mouse_int33, (CPU *cpu), (cpu)) \
    X(port_out8,   (CPU *cpu, uint16_t port, uint8_t val), (cpu, port, val)) \
    X(port_out16,  (CPU *cpu, uint16_t port, uint16_t val), (cpu, port, val)) \
    X(dispatch_near, (CPU *cpu, unsigned seg, unsigned off), (cpu, seg, off)) \
    X(dispatch_far,  (CPU *cpu, unsigned seg, unsigned off), (cpu, seg, off)) \
    X(recomp_div0,     (const char *kind), (kind)) \
    X(recomp_missing,  (CPU *cpu, const char *name), (cpu, name)) \
    X(recomp_unlifted, (CPU *cpu, unsigned lin), (cpu, lin)) \
    X(recomp_return,   (CPU *cpu, unsigned seg, unsigned off), (cpu, seg, off)) \
    X(recomp_tick,     (CPU *cpu), (cpu)) \
    X(recomp_enter,    (const char *fn), (fn)) \
    X(recomp_inside_miss, (unsigned seg, unsigned off), (seg, off)) \
    X(recomp_real_return_pop, (void), ()) \
    X(recomp_real_return_pop_to, (unsigned lin), (lin)) \
    X(recomp_sp_check, (unsigned fn, uint16_t sp0, uint16_t ss0, uint16_t bp0, CPU *cpu), (fn, sp0, ss0, bp0, cpu))

#define DS_MODULE_FIELD(ret, name, params, args) ret (*name) params;
#define DS_MODULE_VFIELD(name, params, args) void (*name) params;
typedef struct DsRuntimeApi {
    int abi;                         /* DS_MODULE_ABI */
    int cpu_size, game_size;         /* sizeof(CPU), sizeof(GameDesc), as the program was built */
    DS_MODULE_FUNCS(DS_MODULE_FIELD)
    DS_MODULE_VOIDS(DS_MODULE_VFIELD)
    void (*trace_str)(const char *text);   /* trace(), already formatted */
    uint16_t *drv_seg;               /* g_drv_seg */
    int *tick_budget;                /* g_recomp_tick_budget */
    uint16_t *enter_ip;              /* recomp_enter_ip */
    uint32_t *watch;                 /* vga.c's g_watch (DS_WATCH), which the module's inline writes look at */
    uint32_t *code_base;             /* code_names.c's g_code_base: where each module's name points (code_names.h) */
} DsRuntimeApi;
#undef DS_MODULE_FIELD
#undef DS_MODULE_VFIELD

/* What a module exports: the table in, its game out (NULL: built for another program). */
typedef const GameDesc *(*DsModuleInit)(const DsRuntimeApi *api);
#define DS_MODULE_INIT "ds_module_init"

/* The runtime's side (modules.c) */
const GameDesc *module_load(const char *build_dir, char *why, size_t nwhy);   /* NULL: none there, or refused (why says) */
void module_unload(const GameDesc *g);
const char *module_file(void);                    /* "game.dll" or "game.so" */

#endif

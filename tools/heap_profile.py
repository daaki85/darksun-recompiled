"""Emit wrappers for an opt-in developer lift. All offsets refer to the loaded image."""
from pathlib import Path


def probes(layout):
    base = layout['load_seg'] * 16
    if layout['exe_size'] == 611408:
        alloc, free, realloc = 0x1231, 0x1127, 0x138E
        open_graph, close_graph = base + 0x1E013, base + 0x1E0E8
    elif layout['exe_size'] == 634416:
        alloc, free, realloc = 0x15A5, 0x149B, 0x1702
        module = next(m for m in layout['modules'] if m['index'] == 31)
        open_graph = module['seg'] * 16 + 0x386
        close_graph = module['seg'] * 16 + 0x46F
    else:
        return {}
    return {base + alloc: 'alloc', base + free: 'free', base + realloc: 'realloc',
            open_graph: 'open', close_graph: 'close'}


def write_wrappers(out, layout, profile, name_of):
    sl = layout['exe_size'] == 611408
    with (Path(out) / 'recomp_heap.c').open('w') as f:
        f.write('#define _GNU_SOURCE\n#include "recomp_all.h"\n')
        f.write(f'#define HEAP_VARS {0xFE7 if sl else 0x135B}\n')
        f.write(f'#define MAP_FLAG {layout["dgroup"] * 16 + (0x1F82 if sl else 0x265C)}\n')
        f.write(f'#define REGION {layout["dgroup"] * 16 + (0x117C if sl else 0x140C)}\n')
        fight_seg = layout['load_seg'] + (0x377E if sl else 0x3C10)
        f.write(f'#define FIGHT_STATE {fight_seg * 16 + 0x19}\n')
        f.write('#include "heap_profile.h"\n')
        for address, op in profile.items():
            name = name_of(address)
            f.write(f'extern void {name}_original(CPU *);\n'
                    f'void {name}(CPU *cpu) {{ profile_call(cpu, OP_{op.upper()}, "{name}", {name}_original); }}\n')

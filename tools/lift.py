#!/usr/bin/env python3
"""Translate every function in functions.json to C, with pcrecomp's lift16.

Each function is decoded against its code segment's base, so its
instructions' addresses are IPs and the lifter's func_start is the segment's
linear base. Functions are named by linear entry address (fn_C30F0 lives at
C30F:0000 + ...). Far calls to an overlay entry stub go straight to the code
the stub jumps to, since every module stays where build_image.py put it.

Output: build/<game>/gen/recomp_NNN.c, recomp_all.h, recomp_dispatch.c
"""
import argparse
import json
import os

from dsimage import Image, OpType
from code_names import CODE_LO, CODE_N
from syms import load as load_syms
from decode16 import Instruction, Operand
import lift16
from lift16 import Lifter

# One C file holds this many functions at most, and this many characters of C unless one function is longer:
# a file is compiled on one core, so big ones finish last, alone, and each holds the most memory.
CHUNK, CHUNK_SIZE = 80, 200_000

# One program holds both games, so every generated symbol carries the game's
# tag; the runtime picks a game by the size of the DSUN.EXE it is pointed at.
GAMES = {
    611408: ('ds1', 'Dark Sun: Shattered Lands'),
    634416: ('ds2', 'Dark Sun: Wake of the Ravager'),
    70288: ('ct', 'Dark Sun: character transfer'),      # CHARTRAN.EXE unpacked (tools/unlzexe.py)
}
TAG = 'ds1'

# Routines answered by a few lines of C instead of being lifted, by their place in the
# resident image (the linear entry less the load segment's, so the table holds wherever
# tools/build_image.py loads the game) and by the EXE's size (one table per game). Each is
# (C body, why). Far routines end in `cpu->sp += 4`: the caller pushed CS:IP.
NATIVE = {
    611408: {   # Shattered Lands, GOG 1.10
        0x3725A: ('cpu->ax = 0; cpu->sp += 4;',
                  'VROOMM init (load+3653:0D2A, from _INIT_): every module is already '
                  'in place and its stubs patched, so the manager must not install '
                  'INT 3Fh or take over the descriptors'),
        0x36E1E: ('cpu->ax = 0; cpu->sp += 4;',
                  'VROOMM: cache overlays in expanded/extended memory -- nothing to cache'),
        0x36FE8: ('cpu->ax = 0; cpu->sp += 4;',
                  'VROOMM: the other memory-cache set-up, same reason'),
    },
    634416: {   # Wake of the Ravager, GOG 1.1: the same three routines, found by their bytes
        0x3BB77: ('cpu->ax = 0; cpu->sp += 4;', 'VROOMM init (from _INIT_)'),
        0x3B73B: ('cpu->ax = 0; cpu->sp += 4;', 'VROOMM: cache overlays in EMS/XMS'),
        0x3B905: ('cpu->ax = 0; cpu->sp += 4;', 'VROOMM: the other memory-cache set-up'),
    },
}


# Borland's farmalloc, farfree and farrealloc in the resident image (places as NATIVE's, by the EXE's
# size; the sequel's found by their bytes, the same run-time's). Each is entered through the runtime
# first (recomp_far_heap, runtime/code_names.c), which serves the big blocks from upper memory and
# leaves the rest to the routine itself.
FAR_HEAP = {
    611408: (0x1231, 0x1127, 0x138E),
    634416: (0x15A5, 0x149B, 0x1702),
}
# The overlay modules' code gets names of its own: the first module's, and how many names there are
# (CODE_LO, CODE_N: runtime/code_names.h's, read from the header by code_names.py).

# Functions that move the stack on purpose, left out of the --spcheck audit (places in the
# resident image, as NATIVE's).
SP_OK = {
    611408: {
        0x00699,   # Borland's struct-by-value push: makes room below its return address
        0x01D3A, 0x00220,   # the start-up's argv/env builders
    },
    634416: {               # Wake of the Ravager: the same run-time
        0x00699,
        0x02877, 0x00220,
    },
}


def name_of(lin):
    return f'{TAG}_fn_{lin:05X}'


# The games play every digital effect through one routine, called from a dozen and a half places; the program plays the effect from
# where it is on the map (runtime/sound_place.c), so each of them says who it is first: the routine (in DSUN.EXE),
# and where the calling function's frame has the figure or the spot (sound_place.h's numbers). A call left out is a menu's.
# (The callers and their frames: ElWardoLoco's decompile of the games.)
SOUND_ASKED, SOUND_LANDS = 0, 6
SOUND_ROUTINE = {False: 0x1F05F, True: 0x22212}
SOUND_FROM = {                                  # sequel: (the calling function's first byte, its end, who)
    False: ((0x1FB03, 0x1FB12, 7), (0x24F1F, 0x25255, 1), (0x5883A, 0x58C52, 5), (0x7511B, 0x756A7, 2),
            (0x77862, 0x77A21, 4), (0x78C19, 0x78FFA, 2), (0x81C90, 0x81E21, 2)),
    True: ((0x23100, 0x2310F, 7), (0x28B60, 0x29158, 1), (0x5CE80, 0x5D37D, 5), (0x6500F, 0x654BC, 2),
           (0x7E32C, 0x7E907, 2), (0x80CDB, 0x80ECE, 4), (0x89D95, 0x8A191, 2), (0x8A191, 0x8A368, 2), (0x8E950, 0x8EB90, 2),
           (0x8F4D1, 0x8F76E, 3), (0x8F76E, 0x8F9C3, 2))}
# (the calls by which a spell's function plays it where it lands, not at its caster)
SOUND_LANDING = {False: (0x751D7, 0x75374), True: (0x7E488, 0x7E644)}


def sound_calls(img, res_base, sequel):
    """(the sound routine's linear address, {a call to it, linear: who}); (None, {}) in a game whose routine isn't there."""
    header = 0x5200 if sequel else 0x5400
    routine = res_base + SOUND_ROUTINE[sequel] - header
    if img.mem[routine:routine+3] != bytes.fromhex('55 8b ec'):
        return None, {}
    who = {}
    for first, end, kind in SOUND_FROM[sequel]:
        delta = next((m['seg'] * 16 - m['file'] for m in img.layout['modules'] if m['seg'] and m['file'] <= first < m['file'] + m['size']),
                     res_base - header)
        for at in range(first, end):
            if img.mem[delta+at] == 0x9A and int.from_bytes(img.mem[delta+at+1:delta+at+3], 'little') + \
                    int.from_bytes(img.mem[delta+at+3:delta+at+5], 'little') * 16 == routine:
                who[delta+at] = SOUND_LANDS if at in SOUND_LANDING[sequel] else kind
    return routine, who


class SiteLifter(Lifter):
    """The mod's INT sites: the helper's handler may step over data after the
    INT, or send the game on elsewhere by changing the return address in the
    interrupt frame. The lifted iret records where it returned to (cpu->cs:ip);
    after the INT the code compares that with the address it expects and, when
    they differ, jumps there through a switch over the function's labels (or
    dispatches, for an address outside the function)."""

    def __init__(self, known_funcs, sites, seg, real_returns=False, real_ret_sites=(), far_call=None, sounds=None):
        super().__init__(known_funcs=known_funcs)
        self.sites = sites          # function-relative IPs of the INT sites
        self.seg = seg
        self.real_ret_sites = set(real_ret_sites)   # linear return addresses the helper reads off the stack
        self.far_call = far_call    # the helper's routine (linear) that calls the game's far, its address after the call
        self.sounds = sounds or {}  # a call to the games' sound routine (linear): who asks (SOUND_FROM)
        self.used = False
        # The helper's near calls push their real return address: some of its
        # routines read an argument byte after the call through it (and one
        # recognises its caller by it) before returning past it.
        self.real_returns = real_returns

    def lift_instruction(self, inst, func_start):
        at = inst.offset + inst.length - 2
        src = getattr(self, 'smc_reads', {}).get(at)
        if src is not None and inst.length >= 2:
            # An overlay's word fixed up from a selector the helper rewrites (tools/build_image.py,
            # smc_reads): the selector's word now in the segment table copied over it, as the
            # overlay manager would have fixed it up, and the instruction reads it (smc_imm).
            self._emit_label(inst.address)
            self._emit(f'mem_write16(cpu, SEG_{self.seg:04X}, 0x{(at - self.seg * 16) & 0xFFFF:04X}, '
                       f'mem_read16(cpu, 0x{src >> 4:04X}, 0x{src & 0xF:X}));',
                       'a selector the helper rewrites: its segment now')
        if (inst.mnemonic == 'call' and inst.op1 and inst.op1.type == OpType.REL16
                and (inst.op1.disp & 0xFFFF) == ((inst.address + inst.length) & 0xFFFF)):
            # `call .here / .here: pop si`: the mod's least-scores patch (dos/least_scores.asm)
            # learns where it runs. Not a call: the next instruction's address pushed, as the
            # hardware does, and on. (Lifted as a call, the routine's tail ran twice and popped
            # the caller's frame with it: the creation screen's die routine then returned to
            # nowhere, 2026-11-16.)
            nxt = (inst.address + inst.length) & 0xFFFF
            self._emit_label(inst.address)
            self._emit(f'push16(cpu, 0x{nxt:04X});', 'call to the next instruction: its address, read by the pop')
            return
        if (self.real_returns and inst.mnemonic == 'call' and inst.op1 and inst.op1.type == OpType.REL16
                and (func_start + (inst.op1.disp & 0xFFFF)) in self.known_funcs):
            target = self.known_funcs[func_start + (inst.op1.disp & 0xFFFF)]
            ret = (inst.address + 3) & 0xFFFF           # the byte after the call itself
            back = (inst.address + inst.length) & 0xFFFF  # where the callee comes back to: past any argument byte
            self._emit_label(inst.address)
            # The callee says where it came back to (its lifted ret pops the
            # address into cpu->ip): a routine that pops the return address and
            # jumps through it later (TEXT_ENTER) has run the rest of this
            # function already, and the iret at the end of that left the game's
            # address there; carrying on here would run it a second time.
            self._emit(f'cpu->cs = SEG_{self.seg:04X}; cpu->ip = 0x{back:04X};', 'where a ret comes back to')
            far = self.far_call is not None and self.seg * 16 + (inst.op1.disp & 0xFFFF) == self.far_call
            if far:
                # The game's routine returns here by its own retf, whose dispatch would run the code here as a new
                # function: a turn of a loop deeper each time (DSCLOG's SHAPE_PLAY, a frame a turn, ended Shattered
                # Lands with 2,000 calls inside one another as a druid changed, 2026-12-26). Listed as a real return
                # address, it is a return to this call; with the list full, it goes the old way.
                self._emit(f'{{ int _rp = recomp_real_return_push(0x{self.seg * 16 + back:05X});')
            self._emit(f'push16(cpu, 0x{ret:04X});', 'near call: the real return address')
            self._emit(f'{target}(cpu);', f'call {inst.op1!r}')
            if far:
                self._emit(f'if (_rp) {{ recomp_real_return_pop_to(0x{self.seg * 16 + back:05X}); '
                           f'cpu->cs = SEG_{self.seg:04X}; cpu->ip = 0x{back:04X}; }} }}', 'the game\'s routine came back')
            self.func_calls.add(target)
            if getattr(self, 'unwind_sp', False):
                self._emit('if (cpu->ss == _ss0 && (int16_t)(cpu->sp - _sp0) > 0) return;', 'a callee unwound past this frame')
            # (IP alone: a far call the callee made into the game leaves cpu->cs
            # the game's, and a near ret cannot change the segment)
            self._emit(f'if (cpu->ip != 0x{back:04X}) goto resume_{self.func_name}; cpu->cs = SEG_{self.seg:04X};',
                       'the callee went on elsewhere')
            self.used = True
            return
        who = self.sounds.get(self.seg * 16 + inst.address)
        if who is not None:
            self._emit_label(inst.address)
            self._emit(f'port_out8(cpu, PORT_SOUND_FROM, {who});', 'who asks for the sound')
        ret_lin = self.seg * 16 + ((inst.address + inst.length) & 0xFFFF)
        if (not self.real_returns and inst.mnemonic == 'call' and inst.op1
                and inst.op1.type in (OpType.REL16, OpType.FAR) and ret_lin in self.real_ret_sites):
            # The helper reads this call's return address off the stack: the mod's SPREAD_GATHER
            # (a fight's end is the gather routine called from here), and the dice log, whose
            # rolls are told apart by the code after the call to rand() and after the call to
            # rand()'s caller (dice_return_sites). The real address is pushed in place of the
            # stand-in; the callee's ret, finding it among those pushed (recomp_real_return),
            # returns to its C caller as for the stand-in.
            n0 = len(self.output)
            super().lift_instruction(inst, func_start)
            new = self.output[n0:]
            at = [i for i, l in enumerate(new) if 'push16(cpu, 0xFFFF);' in l.split('/*')[0]]
            call = [i for i, l in enumerate(new) if '(cpu);' in l.split('/*')[0] and 'push16' not in l.split('/*')[0]]
            if len(at) == 1 and len(call) == 1 and call[0] > at[0]:
                ip = ret_lin - self.seg * 16
                i, j = at[0], call[0]
                new[i] = new[i].replace('push16(cpu, 0xFFFF);', f'{{ int _rp = recomp_real_return_push(0x{ret_lin:05X}); '
                                        f'push16(cpu, _rp ? 0x{ip:04X} : 0xFFFF);', 1)
                code, sep, comment = new[j].partition(' /*')
                new[j] = code.rstrip() + f' if (_rp) recomp_real_return_pop_to(0x{ret_lin:05X}); }}' + (sep + comment if sep else '')
                self.output[n0:] = new
            return
        near = inst.op1 and (inst.op1.type == OpType.REG16 or inst.op1.type == OpType.MEM and inst.op1.size != 4)
        if (self.real_returns and inst.mnemonic == 'jmp' and near
                and not getattr(self, 'jump_tables', {}).get(inst.address)):
            # `pop dx ... jmp dx`: a helper routine that came back by hand to the real return address
            # its caller pushed (DSCLOG's REC_FRAME, under MN_REC and the other records). That
            # address is in the middle of the caller's lifted code, no function's entry: the
            # dispatch finds none and leaves CS:IP as they were (the last callee's way back), so the
            # caller took it for a return elsewhere and the game went astray (the cahulaks' tangle
            # in a fight, 2026-11-29). CS:IP set to the target first, as a ret would leave them: the
            # caller's check then finds its own way back and carries on. So too through a word (`pop
            # word [cs:pp_ret] ... jmp word [cs:pp_ret]`: DSCLOG2's PP_DRAW, a second button beside Turn
            # Undead on the sequel's USE screen, ended the game, 2026-12-26).
            n0 = len(self.output)
            super().lift_instruction(inst, func_start)
            new = self.output[n0:]
            for i, l in enumerate(new):
                code, sep, comment = l.partition(' /*')
                if code.strip().startswith('recomp_dispatch(cpu, ') and code.rstrip().endswith('return;'):
                    args = code.strip()[len('recomp_dispatch(cpu, '):-len('); return;')]
                    seg, _, target = args.partition(', ')
                    indent = code[:len(code) - len(code.lstrip())]
                    new[i] = (f'{indent}{{ uint16_t _t = {target}; cpu->cs = {seg}; cpu->ip = _t; '
                              f'recomp_dispatch(cpu, {seg}, _t); return; }}' + (sep + comment if sep else ''))
            self.output[n0:] = new
            return
        if self.real_returns and inst.mnemonic == 'ret':
            # the real return address popped: the caller checks it
            self._emit_label(inst.address)
            extra = f' cpu->sp += 0x{inst.op1.disp:X};' if inst.op1 else ''
            self._emit(f'cpu->ip = pop16(cpu);{extra} return;', 'ret' + (f' 0x{inst.op1.disp:X}' if inst.op1 else ''))
            return
        if inst.mnemonic == 'int' and inst.op1 and inst.op1.disp != 0x3F:
            # Every INT's frame carries the real return address: a handler
            # that returns with `retf 2` instead of iret (the mod's pointer
            # probe does) dispatches to it, and a stale IP there is a jump
            # into whatever happens to be at that address.
            nxt = (inst.address + inst.length) & 0xFFFF     # after the INT and any data the handler steps over
            frame_ip = (inst.address + 2) & 0xFFFF           # what the CPU would push: right after the INT itself
            self._emit_label(inst.address)              # (before the assignment: a jump here must set them too)
            self._emit(f'cpu->cs = SEG_{self.seg:04X}; cpu->ip = 0x{frame_ip:04X};', 'the return address the frame carries')
            super().lift_instruction(inst, func_start)
            if inst.address in self.sites:
                self._emit(f'if (cpu->ip != 0x{nxt:04X} || cpu->cs != SEG_{self.seg:04X}) goto resume_{self.func_name};',
                           'the handler moved the return address')
                self.used = True
        else:
            super().lift_instruction(inst, func_start)


def dice_return_sites(img, funcs):
    """The call sites whose real return address the mod's dice log needs (linear, after the call).
    The helper records each roll with the code after the call to rand() and after the call to
    rand()'s caller (its frame's [BP+2]: the Loader tells the rolls apart by those bytes, and
    names a few by the address); the probes (the saving throw's, the AC's and the rest, INTs in
    the game's routines) the same, a level up. So: every call to a game routine holding one of
    the mod's INTs (rand() starts with one), and every call to a routine that calls one of those.
    Everywhere else the lifter's stand-in (FFFFh) stays."""
    hooked, sites, owner_calls = set(), {}, {}
    for lin, f in funcs.items():
        cs = f['cs']
        if cs in img.tsr_segs:
            continue
        for ip in f['ips']:
            ins = img.decode_at(cs, ip)
            if ins is None:
                continue
            o = ins.op1
            if ins.mnemonic == 'int' and o is not None and o.disp in img.mod_vectors:
                hooked.add(lin)
            elif ins.mnemonic == 'call' and o is not None and o.type in (OpType.REL16, OpType.FAR):
                t = cs * 16 + (o.disp & 0xFFFF) if o.type == OpType.REL16 else o.far_seg * 16 + o.disp
                t = img.stub_target.get(t, t)
                sites.setdefault(t, []).append(cs * 16 + ((ip + ins.length) & 0xFFFF))
                owner_calls.setdefault(lin, set()).add(t)
    callers = {lin for lin, ts in owner_calls.items() if ts & hooked}
    return {r for t in hooked | callers for r in sites.get(t, ())}


# tsr.host_panel's keys in the order of runtime.h's HP_* (the GameDesc's table)
HOST_PANEL_ORDER = ('panel_blit', 'panel_shown', 'panel_pseg', 'panel_page', 'pointer_ds', 'panel_off',
                    'panel_seg', 'panel_top', 'panel_rows', 'panel_x0', 'panel_w', 'panel_h_most',
                    'shown_page', 'screen_is', 'pointer_hide', 'pointer_was', 'pointer_kind', 'pointer')

def in_files(bodies):
    """The functions' C, in order, a list for each file (CHUNK, CHUNK_SIZE)."""
    files, size = [], 0
    for body in bodies:
        if not files or len(files[-1]) == CHUNK or size + len(body) > CHUNK_SIZE:
            files.append([])
            size = 0
        files[-1].append(body)
        size += len(body)
    return files


def add_entries(known, wrappers):
    """The entries in the middle of functions (address -> wrapper) added to the known functions (address -> name). Never
    over a function of its own: one found since as a call's target may still be listed in inside.txt, from an older
    helper's build, and a wrapper in its place left the calls to it by name with no function to go to."""
    for lin, wrapper in wrappers.items():
        known.setdefault(lin, wrapper)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('build', nargs='?', default='build/ds1')
    ap.add_argument('--spcheck', action='store_true',
                    help='wrap every function to report the ones that leave the guest stack unbalanced')
    a = ap.parse_args(argv)
    img = Image(a.build)
    funcs = {int(k, 16): v for k, v in
             json.load(open(os.path.join(a.build, 'functions.json'))).items()}

    global TAG
    exe_size = img.layout['exe_size']
    TAG, title = GAMES.get(exe_size, (f'x{exe_size}', os.path.basename(img.layout['exe'])))
    if img.layout.get('mod'):
        TAG += 'o'                    # the mod's build of the game: its own entry beside the plain one
    res_base = img.layout['load_seg'] * 16
    panel_hooks = {}
    far_finder = None
    # The shop has an outer event loop and a blocking wait for input.
    shop_waits = {int(a,16): site['name'] for a,site in img.layout.get('int_sites',{}).items()
                  if site.get('name') in ('shop_shine', 'shop_loop')}
    shelf_draw = event_pop = None
    quote_site = None
    sheet_sites = {}
    flight_steps = {}
    burst_sites = {}
    store_ways = set()
    map_scenes = {}
    if TAG in ('ds1', 'ds1o', 'ds2', 'ds2o'):
        sequel = TAG.startswith('ds2')
        damage = (img.layout.get('tsr') or {}).get('inventory_damage', {})
        if damage:
            panel_hooks[damage['wide_damage_begin']] = 3
            panel_hooks[damage['wide_damage_emit']] = 4
        # A missile, a thrown weapon and a spell's bolt all fly in one loop with no timer in it: each
        # of its 4-pixel steps is drawn, then the program waits a little (flight_step in runtime/bios.c).
        flight, step = (0x8EC58, 0x8F0BE) if sequel else (0x81ED5, 0x82314)
        for module in img.layout['modules']:
            if module['file'] <= flight < step < module['file'] + module['size']:
                delta = module['seg'] * 16 - module['file']
                if img.mem[delta+step:delta+step+7] == bytes.fromhex('83 46 f8 04 c4 5e fc'):
                    flight_steps[delta+flight] = step - module['file']
        # A blow's burst with its damage: from its picture's drawing to the flip that shows it, the program
        # knows each dot as the burst's own (vga_burst in runtime/vga.c).
        burst, draw, flip = (0x8F4D1, 0x8F670, 0x8F725) if sequel else (0x8269E, 0x82824, 0x828D9)
        opened = bytes.fromhex('55 8b ec 83 ec 18 56 57')
        drawing = bytes.fromhex('8a 46 fe b4 00 50 66 ff 36' if sequel else '8a 46 ff b4 00 50 66 ff 36')
        for module in img.layout['modules']:
            if module['file'] <= burst < flip < module['file'] + module['size']:
                delta = module['seg'] * 16 - module['file']
                if all(img.mem[delta+at:delta+at+len(code)] == code for at, code in
                       ((burst, opened), (draw, drawing), (flip, bytes.fromhex('6a ff 9a 14 58')))):
                    burst_sites[delta+burst] = (draw - module['file'], flip - module['file'])
        # The sequel's two scenes drawn over its map: the Tarrasque's death and the breaking of the Elderbrain's tank. The
        # program knows when one begins, when its first picture is about to come and when it is over (map_scene in runtime/wide.c).
        for scene, first, picture in ((0x89D95, 0x89E77, '04 2b'), (0x8A191, 0x8A262, '08 2b')) if sequel else ():
            for module in img.layout['modules']:
                if module['file'] <= scene < first < module['file'] + module['size']:
                    delta = module['seg'] * 16 - module['file']
                    if all(img.mem[delta+at:delta+at+len(b)] == b for at, b in
                           ((scene, b'\x55\x8b\xec'), (first, bytes.fromhex('16 8d 46 fc 50 66 68' + picture)))):
                        map_scenes[delta+scene] = first - module['file'], 24 if picture == '08 2b' else 22
        # The two ways into the game's picture memory: a picture read back from the store, and one
        # looked up or read anew. Either makes room first, moving the other pictures down over the
        # gaps before their addresses follow, so a map pass begun in there reads pictures that are
        # not where the table says (wide_store_scope in runtime/wide.c).
        for off, code in (((0x24FF7, '55 8b ec 83 ec 04 8b 56 06'), (0x25368, '55 8b ec 83 ec 08 56 80 7e 08 00')) if sequel else
                          ((0x2096A, '55 8b ec 83 ec 04 8b 56 06'), (0x20BA6, '55 8b ec 83 ec 08 56 57 8b 7e 06'))):
            code = bytes.fromhex(code)
            if img.mem[res_base+off:res_base+off+len(code)] == code:
                store_ways.add(res_base + off)
        # Ravager also services an open inventory from its outer event pump.
        if sequel and shop_waits:
            poll = res_base + 0x2A42F
            if img.mem[poll:poll+6] == bytes.fromhex('55 8b ec 83 ec 02'):
                panel_hooks[poll] = 11
        # Where a click with the walk's pointer sends the party (member, x and y in the game's screen): a click on
        # the wide map beyond that screen gives it the spot itself (walk_beyond in runtime/wide.c).
        walk = res_base + (0x1E1E3 - 0x5200 if sequel else 0x1B097 - 0x5400)
        code = bytes.fromhex('55 8b ec 83 ec 08 56 57 8b 76 06 8b 7e 08 c7 46 fa 0f 00 8b c7 03 06')
        if img.mem[walk:walk+len(code)] == code:
            panel_hooks[walk] = 14
        # What the pointer looks like over a point (x and y in the game's screen): beyond that screen it is asked
        # about the spot under the hand, not its stand-in at the edge (pointer_beyond).
        look = res_base + (0x20498 - 0x5200 if sequel else 0x1D66A - 0x5400)
        code = bytes.fromhex('55 8b ec 83 ec 02 56 57 8b 7e 06 be 9d 4a 83 3e' if sequel else '55 8b ec 56 57 8b 7e 06 be 71 17 83 3e b8 11 02')
        if img.mem[look:look+len(code)] == code:
            panel_hooks[look] = 15
        # Its finder (camera x and y, the point's x and y; the thing there): it knows its own view only, so beyond it
        # the program answers (wide_far_thing). The mod's helper has its own way in at the same place.
        finder = res_base + (0x29DBD - 0x5200 if sequel else 0x25B52 - 0x5400)
        if img.mem[finder+6:finder+14] == bytes.fromhex('56 57 8b 7e 06 8b 46 08' if sequel else '56 57 8b 76 06 8b 7e 08'):
            far_finder = finder
        # The map's main loop, once a pass, and its routine that centres the view on a point (x, y, 1: draw it): where
        # the wide picture stands still at the map's edge the player's scrolling stops too (scroll_pass, scroll_centre).
        for at, code, event in (((0x201B2, '55 8b ec 83 ec 06 c6 46 fb 00 9a bd 3d', 16), (0x219E3, '55 8b ec 8b 46 06 05 60 ff 25 f8 ff a3 08 14', 17)) if sequel else
                                ((0x1CA61, '55 8b ec 83 ec 04 56 33 f6 9a 46 32', 16), (0x1E871, '55 8b ec 8b 46 06 05 60 ff 25 f8 ff a3 78 11', 17))):
            at += res_base - (0x5200 if sequel else 0x5400)
            code = bytes.fromhex(code)
            if img.mem[at:at+len(code)] == code:
                panel_hooks[at] = event
        # The overhead map takes a click and centres the view there: the player's wish, so the wide picture goes along
        # (overhead_click in runtime/wide.c).
        overhead = 0x89AD7 if sequel else 0x7E3A9
        for module in img.layout['modules']:
            if module['seg'] and module['file'] <= overhead < module['file'] + module['size']:
                at = module['seg'] * 16 - module['file'] + overhead
                if img.mem[at:at+16] == bytes.fromhex('55 8b ec 83 ec 04 16 8d 46 fc 50 16 8d 46 fe 50'):
                    panel_hooks[at] = 18
        # The games' queue of events, one taken off it (a far pointer to where it goes): a press that opened a window
        # keeps its release from the slot under it there (event_taken, mouse_told in runtime/wide.c).
        pop = res_base + (0x349C2 if sequel else 0x2FFAC)
        code = bytes.fromhex('55 8b ec 1e 06 53 51 52 57 56 9c fa')
        if img.mem[pop:pop+len(code)] == code:
            event_pop = pop
        # The routine that tells a part of a window what the mouse did on it.
        tell = res_base + (0x2DC35 if sequel else 0x29220)
        code = bytes.fromhex('55 8b ec 83 ec 1c 8b 56 12 39 26')
        if img.mem[tell:tell+len(code)] == code:
            panel_hooks[tell] = 20
        # Both native MORE handlers call these functions through the shop
        # overlay. Resolve them after relocation, including a matched helper.
        prepare_file, draw_file = (0x906D5, 0x908B9) if sequel else (0x8347A, 0x8365D)
        for module in img.layout['modules']:
            # Both paths (enchanted and ordinary) have pushed the final name
            # pointer here, before the native print call clips it to its window.
            sites = ((0x7AF9E, 0x7B086, 9), (0x7ADD7, 0x7AF7B, 10)) if sequel else (
                (0x7286F, 0x72963, 9), (0x726AC, 0x7284C, 10))
            for function, site, event in sites:
                if module['file'] <= function < site < module['file'] + module['size']:
                    delta = module['seg'] * 16 - module['file']
                    if img.mem[delta+site:delta+site+5] == bytes.fromhex('66 ff 76 06 9a'):
                        sheet_sites[delta+function] = (site-module['file'], event)
                        # The windowed print it calls (the item box, INFO and every other window
                        # over the inventory print through it): the wide item board reads its lines.
                        at = delta + site + 5
                        printer = int.from_bytes(img.mem[at+2:at+4], 'little') * 16 + \
                            int.from_bytes(img.mem[at:at+2], 'little')
                        if img.mem[printer:printer+3] == bytes.fromhex('55 8b ec'):
                            panel_hooks[printer] = 12
            if module['file'] <= prepare_file < draw_file < module['file'] + module['size']:
                delta = module['seg'] * 16 - module['file']
                prepare = delta + prepare_file
                if img.mem[prepare:prepare+8] == bytes.fromhex('55 8b ec 83 ec 08 56 57'):
                    panel_hooks[prepare] = 5
                    shelf_draw = delta + draw_file
                    quote_fn, quote_at = (0x90DD4, 0x90EB8) if sequel else (0x83B5B, 0x83C2F)
                    quote_site = (delta + quote_fn, quote_at - module['file'])
        # Resolve the dialogue overlay through the stub, including relocated mod builds.
        dlg_stub = res_base + (0x476C0 if sequel else 0x42CA0) + 0x25
        for module in img.layout['modules']:
            for stub in module['stubs']:
                if stub['stub'] == dlg_stub:
                    panel_hooks[stub['target']] = 2
    sound_routine, sounds = sound_calls(img, res_base, TAG.startswith('ds2')) if TAG[:3] in ('ds1', 'ds2') else (None, {})
    if sounds:
        print(f'  {len(sounds)} calls say who asks for a sound')
    native = {res_base + off: v for off, v in NATIVE.get(exe_size, {}).items()}
    sp_ok = {res_base + off for off in SP_OK.get(exe_size, ())}
    known = {lin: name_of(lin) for lin in funcs}
    syms = load_syms(a.build)          # OpenDS's names (tools/syms.py), as comments only
    # Addresses the game is entered at in the middle of a function (the mod's
    # helper jumps far into the die routine's tail): the runtime notes them in
    # inside.txt; each gets a small entry of its own that starts the function
    # at that instruction (recomp_enter_ip, the switch at the top of its body).
    inside = {}                                 # function lin -> sorted interior ips
    # (which functions hold each address past their first: looked up, not searched for, or a mod's build spent
    # half a minute here asking every function about each address)
    holders = {}                                # address -> its functions, in funcs' order
    for l, v in funcs.items():
        for ip in v['ips'][1:]:
            holders.setdefault(v['cs'] * 16 + ip, []).append(l)
    ip_path = os.path.join(a.build, 'inside.txt')
    if os.path.exists(ip_path):
        for line in open(ip_path):
            toks = line.split()
            if not toks:
                continue
            at = int(toks[0], 16)
            owner = holders.get(at, [])
            if not owner:
                print(f'  inside.txt: {at:05X} is in no function, skipped')
                continue
            # (the rest of the line: the functions on the way there; one of
            #  them owning the address, its resume block carries on there)
            if any(int(t, 16) in owner for t in toks[1:]):
                continue
            inside.setdefault(owner[0], []).append(at - funcs[owner[0]]['cs'] * 16)
    for x in img.layout.get('interior_entries', []):   # (from the helper's source: RS_TAIL)
        at = int(x, 16)
        owner = holders.get(at, [])
        if owner:
            inside.setdefault(owner[0], [])
            if at - funcs[owner[0]]['cs'] * 16 not in inside[owner[0]]:
                inside[owner[0]].append(at - funcs[owner[0]]['cs'] * 16)
        else:
            print(f'  interior entry {at:05X} (the layout) is in no function, skipped')
    smc = set()                                 # (tools/build_image.py, smc_words)
    for x in img.layout.get('smc_words', []):
        smc |= {int(x, 16), int(x, 16) + 1}
    smc_reads = {int(k, 16): int(v, 16) for k, v in img.layout.get('smc_reads', {}).items()}
    for x in smc_reads:
        smc |= {x, x + 1}
    entry_wrappers = {}                         # lin -> wrapper name (extra dispatch entries)
    for stub, target in img.stub_target.items():
        if target in known:
            known[stub] = known[target]

    out = os.path.join(a.build, 'gen')
    os.makedirs(out, exist_ok=True)
    for f in os.listdir(out):
        if f.startswith('recomp_') and f.endswith('.c'):
            os.remove(os.path.join(out, f))

    lift16.DIV0_FN = 'recomp_div0'
    # The combat log's panel drawn by the program (runtime/panel.c; tools/build_image.py's
    # tsr.host_panel): the helper's copy of the picture into video memory returns at once when the
    # program draws it, and the game's routine putting its pointer on says when it starts and ends,
    # so what it draws is kept over the program's panel.
    hp = (img.layout.get('tsr') or {}).get('host_panel')
    hp_vals = [int(hp[k], 16) if isinstance(hp[k], str) else hp[k] for k in HOST_PANEL_ORDER] if hp else None
    hp_blit = hp_vals[0] if hp_vals else None
    # (and the names floating over figures: runtime/fight_text.c, tsr.host_labels)
    label_fns = set((img.layout.get('tsr') or {}).get('host_labels') or ())
    # The plain games use the same drawing routines as the patched ones.
    pointer_offsets = {'ds1': 0x2964D, 'ds2': 0x2E062}
    helper = img.layout.get('tsr') or {}
    cine = helper.get('cine_pointer')
    hp_pointer = hp_vals[-1] if hp_vals else (res_base + pointer_offsets[TAG] if TAG in pointer_offsets else None)
    far_heap = {res_base + off: k for k, off in enumerate(FAR_HEAP.get(exe_size, ()))}
    # Each overlay module's name (runtime/code_names.h), by the segment the image gave it, and the
    # image's words holding that segment (its stubs' far jumps, its descriptor), which the runtime
    # rewrites to the name.
    mods = [m for m in img.layout.get('modules', []) if m.get('seg') is not None]
    if len(mods) > CODE_N:
        raise ValueError(f'{len(mods)} overlay modules: more than the {CODE_N} names runtime/code_names.h has')
    code_names = {m['seg']: CODE_LO + i for i, m in enumerate(mods)}
    code_refs = []
    recs = {r['index']: r for r in img.layout.get('records', [])}
    for m in mods:
        code_refs += [st['stub'] + 3 for st in m['stubs']]
        code_refs.append(img.layout['load_seg'] * 16 + recs[m['record']]['para'] * 16 + 0x10)
    bodies, calls, segs, failed, unhandled, overlaps = [], set(), set(), 0, 0, 0
    ranges = []                                 # [start, end) of each function's code
    real_ret = {int(x, 16) for x in img.layout.get('real_returns', [])}
    if img.layout.get('mod'):
        dice = dice_return_sites(img, funcs)
        real_ret |= dice
        print(f'  {len(dice)} call sites push their real return address (the dice log reads them)')
    for lin in sorted(funcs):
        f = funcs[lin]
        cs = f['cs']
        segs.add(cs)
        name = name_of(lin)
        if lin in native:
            code, why = native[lin]
            bodies.append(f'/* {why} */\nvoid {name}(CPU *cpu)\n{{\n    RECOMP_ENTER("{name}");\n    {code}\n}}')
            continue
        insns = []
        for ip in f['ips']:
            ins = img.decode_at(cs, ip)
            ins.address = ip
            ins.offset = cs * 16 + ip
            insns.append(ins)
        if not insns:
            print(f'  {lin:05X}: no instructions (a stale misses.txt entry?), skipped')
            known.pop(lin, None)                # (no body: no dispatch entry either, or the link fails)
            continue
        ranges.append((lin, cs * 16 + max(i.address + i.length for i in insns)))
        if cs in img.tsr_segs:
            # The helper's own continuations: `push cs / push word .label` builds a far return
            # address into the middle of a routine, which a game routine's retf (or the die
            # routine's tail) comes back to. Each such label is an entry in the middle of the
            # function (recomp_enter_ip), found here rather than one run at a time as a miss.
            for i in range(len(insns) - 1):
                p_, q_ = insns[i], insns[i + 1]
                if (p_.mnemonic == 'push' and p_.op1 and p_.op1.type == OpType.SREG and p_.op1.reg == 1
                        and q_.mnemonic == 'push' and q_.op1 and q_.op1.type == OpType.IMM16):
                    target = q_.op1.disp & 0xFFFF
                    if target in f['ips'][1:]:
                        inside.setdefault(lin, [])
                        if target not in inside[lin]:
                            inside[lin].append(target)
        # Every instruction that can fall through must be followed by the one
        # it falls into: the lifter emits them in order and C falls through.
        # Where it does not (code that jumps into the middle of an instruction,
        # so two decodings overlap), make the fall-through an explicit jump.
        ends = {'ret', 'retf', 'iret', 'hlt', 'jmp', 'jmp far'}
        fixed = []
        for i, ins in enumerate(insns):
            fixed.append(ins)
            nxt = (ins.address + ins.length) & 0xFFFF
            if ins.mnemonic in ends or (i + 1 < len(insns) and insns[i + 1].address == nxt):
                continue
            j = Instruction()
            j.mnemonic, j.address, j.offset, j.length, j.raw = 'jmp', -1, -1, 0, b''
            j.op1 = Operand(type=OpType.REL16, disp=nxt, size=2)
            fixed.append(j)
            overlaps += 1
        insns = fixed
        # every INT of the mod's gets the resume check: any handler may move the return address
        sites_here = {i.address for i in insns if i.mnemonic == 'int' and i.op1 and i.op1.disp in img.mod_vectors}
        lf = SiteLifter(known, sites_here, cs, real_returns=(cs in img.tsr_segs),
                        real_ret_sites=real_ret, far_call=img.far_call, sounds=sounds)
        lf.dispatch = True
        lf.far_base = 0
        lf.iret_frame = True
        # The "callee unwound past this frame" check after calls is for the
        # game's code; the helper's handlers pop their interrupt frame before
        # calling anything, which puts SP above their entry value and made
        # the check return from them early.
        lf.unwind_sp = cs not in img.tsr_segs
        lift16._CODE_SEG = f'{cs:04X}'
        lf.smc_imm = smc                            # (code words the helper rewrites: read from memory)
        lf.smc_reads = smc_reads
        lf.jump_tables = {int(ip): [cs * 16 + arm for arm in arms]
                          for ip, arms in f['tables'].items()}
        resumes = bool(sites_here) or cs in img.tsr_segs      # (the helper's near calls check their return too)
        if lin in sheet_sites:
            # The stock lift normally omits labels on straight-line instructions.
            lf.jump_tables[-2] = [cs * 16 + sheet_sites[lin][0]]
        if lin in flight_steps:
            lf.jump_tables[-3] = [cs * 16 + flight_steps[lin]]
        if lin in burst_sites:
            lf.jump_tables[-4] = [cs * 16 + site for site in burst_sites[lin]]
        if lin in map_scenes:
            lf.jump_tables[-5] = [cs * 16 + map_scenes[lin][0]]
        if resumes or lin in inside:                 # every instruction gets a label: the resume switch needs them
            lf.jump_tables[-1] = [cs * 16 + ip for ip in f['ips']]
        entry_ip = lin - cs * 16
        try:
            body = lf.lift_function(name, insns, cs * 16, is_far=True,
                                    entry_addr=entry_ip if insns[0].address != entry_ip else None)
        except Exception as e:                      # keep going; report it
            failed += 1
            body = (f'/* {name}: lift failed: {e!r} */\n'
                    f'void {name}(CPU *cpu) {{ recomp_unlifted(cpu, 0x{lin:05X}); }}')
        unhandled += body.count('UNHANDLED') + body.count('/* FPU:')
        body = body.replace('(CPU *cpu)\n{', f'(CPU *cpu)\n{{\n    cpu->cs = 0x{cs:04X};', 1)
        if lin == hp_blit:                          # (a near routine: its RET's way back)
            body = body.replace(f'    cpu->cs = 0x{cs:04X};',
                                f'    cpu->cs = 0x{cs:04X};\n    if (port_in8(cpu, PORT_HOST_PANEL)) {{ cpu->sp += 2; return; }}  /* the program draws the panel */', 1)
        if lin in label_fns:                        # (a near routine too)
            body = body.replace(f'    cpu->cs = 0x{cs:04X};',
                                f'    cpu->cs = 0x{cs:04X};\n    if (port_in8(cpu, PORT_HOST_LABELS)) {{ cpu->sp += 2; return; }}  /* the program draws the names over figures */', 1)
        if lin in inside:
            cases = ''.join(f'        case 0x{ip:04X}: recomp_enter_ip = 0; goto L_{name}_{ip:06X};\n' for ip in sorted(inside[lin]))
            k = body.rfind('\n', 0, body.index(f'L_{name}_')) + 1   # the line of the first instruction (or of the goto to a secondary entry)
            body = body[:k] + f'    if (recomp_enter_ip) switch (recomp_enter_ip) {{\n{cases}    }}\n' + body[k:]
            for ip in inside[lin]:
                w = f'{name}__at_{ip:04X}'
                body += f'\nvoid {w}(CPU *cpu) {{ recomp_enter_ip = 0x{ip:04X}; {name}(cpu); }}'
                entry_wrappers[cs * 16 + ip] = w
        # a far return to a real address goes through recomp_return (a tail
        # call, or the mod's helper sending the game on)
        body = body.replace('recomp_dispatch(cpu,_cs,_ip); return; } /* retf', 'recomp_return(cpu,_cs,_ip); return; } /* retf')
        if cs in img.tsr_segs:
            # The helper's retf popping the lifter's sentinel: the routine it stands in for
            # (rand, patched to start with an INT) has returned to its C caller; the game
            # function the INT is in must return too (recomp_return knows the sentinel).
            body = body.replace('if (_ip != 0xFFFF && _ip != 0) recomp_return(cpu,_cs,_ip); return; } /* retf',
                                'if (_ip == 0xFFFF || recomp_real_return_is(_cs, _ip)) { cpu->cs = _cs; cpu->ip = 0xFFFF; } else if (_ip != 0) recomp_return(cpu,_cs,_ip); return; } /* retf')
        # an indirect far jump is the same thing (the helper jumps back into the game that way)
        body = '\n'.join(l.replace('recomp_dispatch(cpu, ', 'recomp_return(cpu, ', 1) if '/* jmp far' in l else l
                         for l in body.split('\n'))
        # an iret says where it went back to (the mod's handlers move it)
        body = body.replace('cpu->sp += 4; cpu->flags = pop16(cpu); return; /* iret */',
                            'cpu->ip = pop16(cpu); cpu->cs = pop16(cpu); cpu->flags = pop16(cpu); return; /* iret */')
        if resumes and getattr(lf, 'used', False):
            cases = ''.join(f'        case 0x{ip:04X}: goto L_{name}_{ip:06X};\n' for ip in f['ips'])
            # Sent outside this function (into the helper, usually): run that code; when it
            # comes back having moved CS:IP into this function, carry on there. An address
            # in the middle of the game's code (an iret's, run on the helper's behalf) is
            # left for the caller (recomp_return).
            block = (f'resume_{name}:\n'
                     f'    if (cpu->ip != 0xFFFF) trace("[resume] {name} -> %04X:%04X (ss:sp %04X:%04X)\\n", cpu->cs, cpu->ip, cpu->ss, cpu->sp);\n'
                     f'    if (cpu->cs == SEG_{cs:04X}) switch (cpu->ip) {{\n{cases}        default: break;\n    }}\n'
                     f'    {{ uint16_t _c = cpu->cs, _i = cpu->ip; recomp_return(cpu, _c, _i);\n'
                     f'      if ((cpu->cs != _c || cpu->ip != _i) && cpu->cs == SEG_{cs:04X}) goto resume_{name};\n'
                     f'      if (cpu->cs == _c && cpu->ip == _i) recomp_inside_miss(_c, _i); }}\n'
                     f'    return;\n')
            k = body.rfind('\n}')
            body = body[:k + 1] + block + body[k + 1:]
        if a.spcheck and lin not in sp_ok:
            body = body.replace(f'void {name}(CPU *cpu)', f'static void {name}__body(CPU *cpu)', 1)
            body += (f'\nvoid {name}(CPU *cpu) {{ uint16_t _s = cpu->sp, _ss = cpu->ss, _bp = cpu->bp; '
                     f'{name}__body(cpu); recomp_sp_check(0x{lin:05X}, _s, _ss, _bp, cpu); }}')
        if cine and lin == helper['load'] * 16 + cine['cp_pass']:
            body = body.replace(f'void {name}(CPU *cpu)', f'static void {name}__cine(CPU *cpu)', 1)
            body += (f'\nvoid {name}(CPU *cpu) {{ port_out16(cpu, PORT_POINTER_TAG, '
                     f'mem_read8(cpu, SEG_{cs:04X}, 0x{cine["cp_op"]:04X}) ? 0xffff : 0x{cine["cp_x"]:04X}); '
                     f'{name}__cine(cpu); port_out16(cpu, PORT_POINTER_TAG, 0); }}')
        if lin == hp_pointer:
            body = body.replace(f'void {name}(CPU *cpu)', f'static void {name}__pointer(CPU *cpu)', 1)
            body += (f'\n/* the game putting its pointer on: what it draws is kept over the program\'s panel */'
                     f'\nvoid {name}(CPU *cpu) {{ port_out8(cpu, PORT_POINTER_TAG, 1); {name}__pointer(cpu); '
                     f'port_out8(cpu, PORT_POINTER_TAG, 0); }}')
        if TAG in ('ds2', 'ds2o') and lin - res_base in (0x1C861, 0x23278, 0x1C141, 0x26984):
            # Wall-clock work from party update (or standalone redraw) to the
            # first real SDL present. Guest input waits can span many seconds.
            kind = {0x1C861: 1, 0x23278: 2, 0x1C141: 3, 0x26984: 3}[lin - res_base]
            body = body.replace(f'void {name}(CPU *cpu)', f'static void {name}__frame(CPU *cpu)', 1)
            body += (f'\nvoid {name}(CPU *cpu) {{ port_out8(cpu, PORT_RAVAGER_FRAME, {kind}); '
                     f'{name}__frame(cpu); port_out8(cpu, PORT_RAVAGER_FRAME, 0); }}')
        if lin in store_ways:
            body = body.replace(f'void {name}(CPU *cpu)', f'static void {name}__store(CPU *cpu)', 1)
            body += (f'\nvoid {name}(CPU *cpu) {{ port_out8(cpu, PORT_PICTURE_STORE, 1); {name}__store(cpu); '
                     f'port_out8(cpu, PORT_PICTURE_STORE, 0); }}')
        if TAG in ('ds1', 'ds1o') and lin == res_base + 0xFF2A and img.mem[lin:lin + 8] == bytes.fromhex('55 8b ec 1e 56 57 0e 1f'):
            # Shattered Lands' own routine for a frame (its only packing): the host marks a magic item's dots (shines.c).
            body = body.replace(f'void {name}(CPU *cpu)', f'static void {name}__guest(CPU *cpu)', 1)
            body += f'\nvoid {name}(CPU *cpu) {{ port_in8(cpu, PORT_RAVAGER_PLNR); {name}__guest(cpu); }}'
        if TAG in ('ds2', 'ds2o') and lin - res_base in (0x1265A, 0x14087, 0x14F52, 0x1708A):
            # (1265Ah draws a frame in runs, Shattered Lands' packing; 14087h PLNR, 14F52h PLAN; 1708Ah a tile)
            port = 'PORT_RAVAGER_TILE' if lin == res_base + 0x1708A else 'PORT_RAVAGER_PLNR'
            # The host accepts a bounded blit only while drawing the
            # speculative world. The original far entry handles every other call.
            body = body.replace(f'void {name}(CPU *cpu)', f'static void {name}__guest(CPU *cpu)', 1)
            body += (f'\nvoid {name}(CPU *cpu) {{ if (port_in8(cpu, {port}) != 0x71) '
                     f'{{ {name}__guest(cpu); return; }} '
                     'uint16_t ip=pop16(cpu), cs=pop16(cpu); '
                     'if (ip != 0xFFFF && ip != 0) recomp_return(cpu,cs,ip); }')
        if TAG in ('ds2', 'ds2o') and lin == res_base + 0x2508F:
            # The sequel's object draw (page, x, y, picture slot, frame, mirror, thing). In a
            # private wide pass the host draws an object whose picture the pass copy no longer
            # holds from the picture it kept, rather than letting the game unpack it again
            # (ravager_object); otherwise the game draws it and the host learns its blits.
            body = body.replace(f'void {name}(CPU *cpu)', f'static void {name}__guest(CPU *cpu)', 1)
            body += (f'\nvoid {name}(CPU *cpu) {{ if (port_in8(cpu, PORT_RAVAGER_OBJECT) != 0x71) '
                     f'{{ {name}__guest(cpu); port_out8(cpu, PORT_RAVAGER_OBJECT, 0); return; }} '
                     'uint16_t ip=pop16(cpu), cs=pop16(cpu); '
                     'if (ip != 0xFFFF && ip != 0) recomp_return(cpu,cs,ip); }')
        if panel_hooks.get(lin) == 5:
            count = '    flags_cmp16(cpu, mem_read16(cpu, cpu->ss, (uint16_t)(cpu->bp - 0x2)), 0x6);'
            body = body.replace(count, '    port_out8(cpu, PORT_WIDE_TEXT, 8);\n' + count, 1)
            enter = '    RECOMP_ENTER('
            body = body.replace(enter, '    port_out8(cpu, PORT_WIDE_TEXT, 5);\n' + enter, 1)
        elif panel_hooks.get(lin) == 2 and img.mem[lin] == 0xCD and img.mem[lin + 1] in img.mod_vectors and \
                f'L_{name}_{lin - cs * 16 + 2:06X}:;' in body:
            # The mod's build: its helper's text probe (an INT in place of the prologue) may give the
            # routine another line in place of the script's (DSCLOG's SWAP: the arena prisoner's ring
            # found on his body), so the dialogue text is read after it, the frame set up (event 13).
            mark = f'L_{name}_{lin - cs * 16 + 2:06X}:;'
            body = body.replace(mark, mark + '\n    port_out8(cpu, PORT_WIDE_TEXT, 13);', 1)
        elif lin == far_finder:
            body = body.replace(f'void {name}(CPU *cpu)\n{{',
                                f'void {name}(CPU *cpu)\n{{\n    if (port_in8(cpu, PORT_WIDE_TEXT)) {{ uint16_t _ip = pop16(cpu), _cs = pop16(cpu); '
                                f'if (_ip != 0xFFFF && _ip != 0) recomp_return(cpu, _cs, _ip); return; }}', 1)
        elif lin in panel_hooks:
            # Observe the far-call arguments before the original prologue.
            body = body.replace(f'void {name}(CPU *cpu)\n{{',
                                f'void {name}(CPU *cpu)\n{{\n    port_out8(cpu, PORT_WIDE_TEXT, {panel_hooks[lin]});', 1)
        if lin == sound_routine:
            body = body.replace(f'void {name}(CPU *cpu)\n{{', f'void {name}(CPU *cpu)\n{{\n    port_out8(cpu, PORT_SOUND_FROM, {SOUND_ASKED});', 1)
        for addr, site in shop_waits.items():
            if addr-cs*16 in f['ips']:
                mark = f'L_{name}_{addr-cs*16:06X}:;'
                guard = 'if (!cpu->di) ' if site == 'shop_shine' else ''
                body = body.replace(mark, mark + '\n    ' + guard + 'port_out8(cpu, PORT_WIDE_TEXT, 11);', 1)
        if lin in sheet_sites:
            site, event = sheet_sites[lin]
            mark = f'L_{name}_{site:06X}:;'
            if mark not in body:
                raise ValueError(f'missing inventory text draw at {mark}')
            body = body.replace(mark, mark + f'\n    port_out8(cpu, PORT_WIDE_TEXT, {event});', 1)
        if lin in flight_steps:
            mark = f'L_{name}_{flight_steps[lin]:06X}:;'
            if mark not in body:
                raise ValueError(f'missing the flight step at {mark}')
            body = body.replace(mark, mark + '\n    port_out8(cpu, PORT_FLIGHT_STEP, 0);', 1)
        if lin in burst_sites:
            for site, on in zip(burst_sites[lin], (1, 0)):
                mark = f'L_{name}_{site:06X}:;'
                if mark not in body:
                    raise ValueError(f'missing the damage burst at {mark}')
                body = body.replace(mark, mark + f'\n    port_out8(cpu, PORT_DAMAGE_BURST, {on});', 1)
        if lin in map_scenes:
            first, event = map_scenes[lin]              # (24: the tank, hidden before its first picture)
            mark = f'L_{name}_{first:06X}:;'
            if mark not in body:
                raise ValueError(f'missing the scene on the map at {mark}')
            body = body.replace(mark, mark + f'\n    port_out8(cpu, PORT_WIDE_TEXT, {event});', 1)
            body = body.replace(f'void {name}(CPU *cpu)', f'static void {name}__scene(CPU *cpu)', 1)
            body += (f'\nvoid {name}(CPU *cpu) {{ port_out8(cpu, PORT_WIDE_TEXT, 21); {name}__scene(cpu); '
                     f'port_out8(cpu, PORT_WIDE_TEXT, 23); }}')
        if quote_site and lin == quote_site[0]:
            mark = f'L_{name}_{quote_site[1]:06X}:;'
            body = body.replace(mark, mark + '\n    port_out8(cpu, PORT_WIDE_TEXT, 7);', 1)
        if lin in (shelf_draw, event_pop):      # (said once it is done, not before)
            event = 6 if lin == shelf_draw else 19
            body = body.replace(f'void {name}(CPU *cpu)', f'static void {name}__done(CPU *cpu)', 1)
            body += (f'\nvoid {name}(CPU *cpu) {{ {name}__done(cpu); '
                     f'port_out8(cpu, PORT_WIDE_TEXT, {event}); }}')
        if lin in syms:
            body = f'/* {syms[lin]["name"]} ({syms[lin]["confidence"]}, OpenDS) */\n' + body
        if lin in far_heap:
            body = body.replace(f'void {name}(CPU *cpu)\n{{', f'void {name}(CPU *cpu)\n{{\n    if (recomp_far_heap(cpu, {far_heap[lin]})) return;', 1)
        if cs in code_names:                    # (a module's function: CS is its name)
            body = body.replace(f'    cpu->cs = 0x{cs:04X};\n', f'    cpu->cs = SEG_{cs:04X};\n', 1)
        bodies.append(body)
        calls |= lf.func_calls

    add_entries(known, entry_wrappers)
    names = sorted(set(known.values()))
    stubs = sorted(c for c in calls if c not in names)

    files = in_files(bodies)
    for i, part in enumerate(files):
        with open(os.path.join(out, f'recomp_{i:03d}.c'), 'w') as fh:
            fh.write('#include "recomp_all.h"\n\n' + '\n\n'.join(part) + '\n')

    with open(os.path.join(out, 'recomp_all.h'), 'w') as fh:
        fh.write('#ifndef RECOMP_ALL_H\n#define RECOMP_ALL_H\n#include "runtime.h"\n\n')
        fh.write('void recomp_sp_check(unsigned fn, uint16_t sp0, uint16_t ss0, uint16_t bp0, CPU *cpu);\n')
        for s in sorted(segs | set(code_names)):
            if s in code_names:                 # an overlay module: its name (runtime/code_names.h)
                fh.write(f'#define SEG_{s:04X} 0x{code_names[s]:04X}   /* the module the image put at {s:04X} */\n')
            else:
                fh.write(f'#define SEG_{s:04X} 0x{s:04X}\n')
        for n in names + stubs:
            fh.write(f'void {n}(CPU *cpu);\n')
        fh.write(f'extern const DrvImage {TAG}_drivers[];\nextern const int {TAG}_ndrivers;\n')
        fh.write('#endif\n')
    with open(os.path.join(out, 'tag.txt'), 'w') as fh:     # read by CMakeLists.txt
        fh.write(TAG + '\n')

    lay = img.layout
    with open(os.path.join(out, 'layout.h'), 'w') as fh:
        fh.write('/* written by tools/lift.py from layout.json */\n')
        fh.write(f'#define GAME_EXE "{lay["exe"]}"\n')
        fh.write(f'#define GAME_PSP 0x{lay["psp_seg"]:04X}\n')
        fh.write(f'#define GAME_ENTRY_CS 0x{lay["entry"]["cs"]:04X}\n')
        fh.write(f'#define GAME_ENTRY_IP 0x{lay["entry"]["ip"]:04X}\n')
        fh.write(f'#define GAME_SS 0x{lay["stack"]["ss"]:04X}\n')
        fh.write(f'#define GAME_SP 0x{lay["stack"]["sp"]:04X}\n')

    with open(os.path.join(out, 'recomp_dispatch.c'), 'w') as fh:
        fh.write('#include "recomp_all.h"\n\n')
        entries = sorted(known.items())
        fh.write(f'static const DispEntry dispatch[{len(entries)}] = {{\n')
        for lin, n in entries:
            fh.write(f'  {{0x{lin:05X}, {n}}},\n')
        fh.write('};\n\n')
        # merged into non-overlapping stretches (functions nest and overlap),
        # so the runtime's binary search over them is sound
        merged = []
        for start, end in sorted(ranges):
            if merged and start <= merged[-1][1]:
                merged[-1][1] = max(merged[-1][1], end)
            else:
                merged.append([start, end])
        ranges = merged
        fh.write(f'static const unsigned ranges[{len(ranges)}][2] = {{\n')
        for start, end in ranges:
            fh.write(f'  {{0x{start:05X}, 0x{end:05X}}},\n')
        fh.write('};\n\n')
        umb = lay.get('umb') or []
        fh.write('static const uint16_t umb[][2] = {\n' + ''.join(f'  {{0x{s:04X}, 0x{n:04X}}},\n' for s, n in umb)
                 + ('  {0, 0},\n' if not umb else '') + '};\n\n')
        cd = 'cd' if TAG in ('ds2', 'ds2o') else ''
        mod = lay.get('mod')
        tsr = lay.get('tsr') or dict(psp=0, cs=0, ip=0, ss=0, sp=0)
        if mod:
            title += ' (Obsidian Edition)'
        fh.write('static const uint32_t code_names[][3] = {\n' + ''.join(
            f'  {{0x{code_names[m["seg"]]:04X}, 0x{m["seg"]:04X}, 0x{m["size"]:X}}},\n' for m in mods)
                 + ('  {0, 0, 0},\n' if not mods else '') + '};\n\n')
        fh.write('static const unsigned code_refs[] = {' + ''.join(f'0x{a:05X},' for a in code_refs)
                 + ('0' if not code_refs else '') + '};\n\n')
        if hp_vals:
            fh.write(f'static const unsigned host_panel[HP_COUNT] = {{\n' + ''.join(f'  0x{v:05X},  /* {k} */\n' for k, v in zip(HOST_PANEL_ORDER, hp_vals)) + '};\n\n')
        fh.write(f'const GameDesc {TAG}_game = {{\n'
                 f'    "{TAG}", "{title}", "{lay["exe"]}", {lay.get("disk_size", exe_size)},\n'
                 f'    0x{lay["psp_seg"]:04X}, 0x{lay["entry"]["cs"]:04X}, 0x{lay["entry"]["ip"]:04X}, '
                 f'0x{lay["stack"]["ss"]:04X}, 0x{lay["stack"]["sp"]:04X},\n'
                 f'    dispatch, {len(entries)}, {TAG}_drivers, &{TAG}_ndrivers, "{cd}",\n'
                 f'    "{os.path.basename(os.path.abspath(a.build))}", "{"obsidian" if mod else ""}",\n'
                 f'    0x{tsr["psp"]:04X}, 0x{tsr["cs"]:04X}, 0x{tsr["ip"]:04X}, 0x{tsr["ss"]:04X}, 0x{tsr["sp"]:04X},\n'
                 f'    0x{tsr.get("code_cs", tsr["cs"]):04X}, "{tsr.get("exe", "")}", 0x{tsr.get("end", 0):05X},\n'
                 f'    ranges, {len(ranges)},\n'
                 f'    umb, {len(umb)},\n'
                 f'    {"host_panel" if hp_vals else "NULL"},\n'
                 f'    code_names, {len(mods)}, code_refs, {len(code_refs)},\n'
                 f'}};\n\n')
        for s in stubs:
            # A call to something no function covers: say so at run time,
            # and keep the stack balanced the way the call site expects.
            pop = 4 if s.startswith('far_') else 2
            fh.write(f'void {s}(CPU *cpu) {{ recomp_missing(cpu, "{s}"); cpu->sp += {pop}; }}\n')

    print(f'lifted {len(bodies)} functions into {len(files)} files; '
          f'{failed} failed, {unhandled} unhandled instructions, '
          f'{len(stubs)} unresolved call targets, {len(segs)} code segments, '
          f'{overlaps} overlapping fall-throughs made explicit')


if __name__ == '__main__':
    main()

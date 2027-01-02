#!/usr/bin/env python3
"""Find the functions in a built image (build_image.py) and what each contains.

Recursive descent from every entry point that can be proven statically:

  * the program's entry (Borland's C0 start-up),
  * every overlay entry stub (the target it now jumps to),
  * the start-up's _INIT_ / _EXIT_ tables (routines nothing else names),
  * every direct near and far call target met on the way,
  * Borland prologues (`push bp / mov bp, sp`) found anywhere in code,
  * far function pointers stored in data (an MZ relocation whose word is a
    code segment, preceded by an offset that lands on a prologue or a stub),
  * addresses a previous run of the game reported as dispatch misses
    (build/<game>/misses.txt), which is how the work list converges.

A function is everything reachable from its entry by jumps that stay inside
its code segment, stopping at ret/retf/iret and at jumps to other functions.
Jump tables (`jmp cs:[bx+table]`, Borland's switch) are followed.

Output: build/<game>/functions.json
"""
import argparse
import json
import os
import sys

from dsimage import Image, OpType, Decoder

JCC = {'jo', 'jno', 'jb', 'jae', 'je', 'jne', 'jbe', 'ja', 'js', 'jns', 'jp',
       'jnp', 'jl', 'jge', 'jle', 'jg', 'loop', 'loopz', 'loopnz', 'jcxz'}
STOP = {'ret', 'retf', 'iret', 'hlt'}


# Tables of near function pointers in DGROUP, per game (by EXE size): offset,
# count and the code segment the handlers run in (paragraphs from the load segment). Nothing in the code names
# these as code (a near pointer has no segment), so they are listed. DS1: the
# GPL script interpreter's opcode handlers (OpenDS, dispatch-table-ds1.md).
NEAR_TABLES = {
    611408: [(0xC0, 0x81, 0x043D)],      # (paragraphs from the load segment)
    634416: [(0x30A, 0x81, 0x072C)],     # DS2: DGROUP:30A, handlers in paragraph 72C + load
}


EMPTY = 16          # bytes of zeros where a list names a routine: nothing is there (main)


class Finder:
    def __init__(self, img, decoded=None):
        self.img = img
        # (cs, ip) -> its instruction, never changed here: each body is gone over twice or more, and by two finders
        self.decoded = {} if decoded is None else decoded
        self.entries = {}          # linear entry -> cs
        self.code_segs = {s['seg']: s['size'] for s in img.segs}
        self.funcs = {}
        self.why = {}

    def decode_at(self, cs, ip):
        at = cs << 16 | ip
        if at not in self.decoded:
            self.decoded[at] = self.img.decode_at(cs, ip)
        return self.decoded[at]

    # -- seeds ---------------------------------------------------------------
    def seed(self, lin, cs=None, why=''):
        lin = self.img.stub_target.get(lin, lin)      # a stub is its target
        if cs is None or lin in self.img.stub_target.values():
            cs = self.img.seg_of(lin)
        if cs is None or lin < cs * 16 or lin - cs * 16 > 0xFFFF:
            return False
        if lin not in self.entries:
            self.entries[lin] = cs
            self.why[lin] = why
            return True
        return False

    def far_lin(self, seg, off):
        return (seg * 16 + off) & 0xFFFFF if seg < 0xF000 else seg * 16 + off

    def is_prologue(self, lin):
        m = self.img.mem
        k = lin
        for _ in range(3):                           # push si/di before bp
            if m[k] in (0x56, 0x57, 0x1E):
                k += 1
        return m[k] == 0x55 and m[k + 1] == 0x8B and m[k + 2] == 0xEC

    def seed_static(self):
        lay = self.img.layout
        e = lay['entry']
        self.seed(e['cs'] * 16 + e['ip'], e['cs'], 'entry')
        if lay.get('tsr'):
            t = lay['tsr']
            self.seed(t['cs'] * 16 + t['ip'], t['cs'], 'tsr-entry')
        for m in lay['modules']:
            for s in m['stubs']:
                self.seed(s['target'], m['seg'], 'stub')
        n = 0
        for s in self.img.segs:
            b = s['seg'] * 16
            blob = self.img.mem[b:b + s['size']]
            k = blob.find(b'\x55\x8B\xEC')
            while k >= 0:
                n += self.seed(b + k, s['seg'], 'prologue')
                k = blob.find(b'\x55\x8B\xEC', k + 1)
        self.seed_init_tables()
        self.seed_data_pointers()
        self.seed_stack_checks()
        dg = lay['dgroup'] * 16
        for off, count, para in NEAR_TABLES.get(lay['exe_size'], []):
            cs = lay['load_seg'] + para
            for i in range(count):
                self.seed(cs * 16 + self.img.u16(dg + off + 2 * i), cs, 'near-table')
        return n

    def seed_stack_checks(self):
        """Borland's other prologue: a function with no locals opens with
        `[push reg...] cmp word [stack_base], sp / ja ok / call far overflow`.
        The entry is before the pushes, so both the pushes' start and the
        compare are seeded (the bodies overlap harmlessly)."""
        m = self.img.mem
        for s in self.img.segs:
            b = s['seg'] * 16
            blob = m[b:b + s['size']]
            k = blob.find(b'\x39\x26')
            while k >= 0:
                if k + 6 < len(blob) and blob[k + 4] == 0x77 and blob[k + 6] == 0x9A:
                    self.seed(b + k, s['seg'], 'stack-check')
                    j = k
                    for _ in range(4):
                        if j > 0 and (0x50 <= blob[j - 1] <= 0x57 or blob[j - 1] in (0x1E, 0x06)):
                            j -= 1
                    if j != k:
                        self.seed(b + j, s['seg'], 'stack-check')
                k = blob.find(b'\x39\x26', k + 1)

    def seed_init_tables(self):
        """Borland's start-up walks {type, priority, far ptr} records between
        two DGROUP offsets it loads into SI and DI."""
        lay = self.img.layout
        cs, ip = lay['entry']['cs'], lay['entry']['ip']
        dg = lay['dgroup'] * 16
        si = None
        pairs = []
        d = self.img.decoder(cs)
        d.pos = ip
        for _ in range(400):
            ins = d.decode_one()
            if ins is None:
                break
            o1, o2 = ins.op1, ins.op2
            if (ins.mnemonic == 'mov' and o1 and o1.type == OpType.REG16 and o2
                    and o2.type == OpType.IMM16):
                if repr(o1) == 'si':
                    si = o2.disp
                elif repr(o1) == 'di' and si is not None:
                    pairs.append((si, o2.disp))
                    si = None
        for a, b in pairs:
            if not (0 < b - a < 0x400 and (b - a) % 6 == 0):
                continue
            for r in range(dg + a, dg + b, 6):
                ctype = self.img.mem[r]
                if ctype == 0xFF:
                    continue
                off, seg = self.img.u16(r + 2), self.img.u16(r + 4)
                if ctype == 0:
                    # a near routine (type 0): called in the start-up's own code segment, its segment word
                    # nothing (read as one, the offset alone was a "function" in the PSP's paragraphs once
                    # the game loaded low, 2026-12-01)
                    self.seed(cs * 16 + off, cs, 'init-table')
                else:
                    self.seed(self.far_lin(seg, off), None, 'init-table')

    def seed_data_pointers(self):
        code = {s['seg'] for s in self.img.segs}
        size = {s['seg']: s['size'] for s in self.img.segs}
        for r in self.img.layout['relocs']:
            if self.img.seg_of(r) is not None and self.img.seg_of(r - 2) is not None:
                # a relocation inside code is an immediate; handled by descent
                if self.in_code_bytes(r):
                    continue
            seg = self.img.u16(r)
            if seg not in code:
                continue
            off = self.img.u16(r - 2)
            lin = seg * 16 + off
            if off < size[seg] and (lin in self.img.stub_target or self.is_prologue(lin)):
                self.seed(lin, seg, 'data-pointer')

    def in_code_bytes(self, lin):
        return False

    # -- descent ---------------------------------------------------------------
    def jump_table(self, cs, insns_before, ins):
        """Arms of `jmp word cs:[bx+table]`, bounded by the `cmp` before it. The search of a list of cases may stand
        further back, with a miss's code between it and the jump (the mod's keys in a talk, gamepatch.one_reply_keys:
        not found, an answer by a number key ended the game, 2026-12-27): then the list's own length must fit the jump."""
        arms = self.arms_of(cs, insns_before[-12:], ins)
        if arms is None:
            arms = self.arms_of(cs, insns_before[-20:], ins, listed=True)
        return arms if arms is not None else self.masked_arms(cs, insns_before, ins)

    def masked_arms(self, cs, insns_before, ins):
        """Arms of a table whose index is masked, not compared: `movzx bx, byte [..] / and bl, 7 / shl bx, 1 /
        jmp cs:[bx+table]` (the mod's turn of the dying Tarrasque, ravager.py's tarr_facing: unread, the jump found no
        function there and Wake of the Ravager's last battle ended the program, 2027-01-01)."""
        o = ins.op1
        if not (self.by_switch(ins) and len(insns_before) >= 2):
            return None
        mask, double = insns_before[-2:]
        if not (double.mnemonic == 'shl' and repr(double.op1) == 'bx' and double.op2 and double.op2.disp == 1
                and mask.mnemonic == 'and' and repr(mask.op1) in ('bl', 'bx')
                and mask.op2 and mask.op2.type in (OpType.IMM8, OpType.IMM16)):
            return None
        m = mask.op2.disp & 0xFFFF
        if not 1 <= m <= 0x3F or m & (m + 1):
            return None
        if repr(mask.op1) == 'bl':                      # (BH is 0 only when BX was filled from a byte just before)
            fill = insns_before[-3] if len(insns_before) > 2 else None
            if not (fill and fill.mnemonic == 'movzx' and repr(fill.op1) == 'bx'):
                return None
        return [self.img.u16(cs * 16 + ((o.disp + 2 * k) & 0xFFFF)) for k in range(m + 1)]

    @staticmethod
    def by_switch(ins):
        """Is this `jmp word cs:[bx+table]`, a switch's jump?"""
        o = ins.op1
        return bool(ins.mnemonic == 'jmp' and o and o.type == OpType.MEM and o.seg == 'cs' and o.base == 'bx' and not o.index)

    def unread_switches(self):
        """Where a switch's jump stands whose arms no function has: run, each ends the program."""
        read = {f['cs'] * 16 + ip for f in self.funcs.values() for ip in f['tables']}
        jumps = {f['cs'] * 16 + ip: lin for lin, f in self.funcs.items() for ip in f['ips']
                 if self.by_switch(self.decode_at(f['cs'], ip))}
        return {at: lin for at, lin in jumps.items() if at not in read}

    def arms_of(self, cs, insns_before, ins, listed=False):
        o = ins.op1
        if not self.by_switch(ins):
            return None
        bound = bx_imm = cx_imm = None
        add_bx_cx = read = False
        for j in insns_before:
            # (the mod's bigger game menu starts its search a word early and steps BX before each look:
            # `mov bx,list-2 / next: inc bx / inc bx / cmp ax,cs:[bx] / je / loop next`, gamepatch.big_menu)
            if any(p and p.type == OpType.MEM and p.seg == 'cs' and p.base == 'bx' for p in (j.op1, j.op2)):
                read = True
            elif j.mnemonic == 'inc' and repr(j.op1) == 'bx' and bx_imm is not None and not read:
                bx_imm += 1
            if j.mnemonic == 'add' and repr(j.op1) == 'bx' and j.op2 and repr(j.op2) == 'cx':
                add_bx_cx = True
            if j.mnemonic == 'int':
                # the mod's INT standing in for `mov cx, N` (its handler does the mov): the
                # original bytes say N (the creation screen's click routine, PROBE_RS_CLICK),
                # first or after others (Wake of the Ravager's NS_ABILITY: "mov [bp-0Ch],ax /
                # mov cx,9" before the abilities routine's effect switch; missed, its arms were
                # run as calls into the middle and Adrenalin Control sent the game astray,
                # 2026-12-06)
                for oi in self.original_insns(cs, j.address):
                    if oi.mnemonic == 'mov' and oi.op1 and oi.op1.type == OpType.REG16 and oi.op2 \
                            and oi.op2.type in (OpType.IMM8, OpType.IMM16):
                        if repr(oi.op1) == 'cx':
                            cx_imm = oi.op2.disp & 0xFFFF
                        elif repr(oi.op1) == 'bx':
                            bx_imm = oi.op2.disp & 0xFFFF
                continue
            if not (j.op1 and j.op1.type == OpType.REG16 and j.op2
                    and j.op2.type in (OpType.IMM8, OpType.IMM16)):
                continue
            reg = repr(j.op1)
            if j.mnemonic == 'cmp' and reg == 'bx':
                bound = (j.op2.disp & 0xFFFF) + 1
            elif j.mnemonic == 'mov' and reg == 'bx':
                bx_imm, read = j.op2.disp & 0xFFFF, False
            elif j.mnemonic == 'mov' and reg == 'cx':
                cx_imm = j.op2.disp & 0xFFFF
        # Borland's sparse switch: bx walks a list of N case values, cx counts
        # down, and the arm offsets follow the list. Word values: the hit
        # jumps through cs:[bx + 2N], so the arms start at list + 2N. Dword
        # values (4 bytes each): `add cx,cx / add bx,cx / jmp cs:[bx+2N]`, so
        # for a hit at index i (bx = list + 4i, cx = N - i) the arm is at
        # list + 2N + 2N + 2i: the arms start at list + 4N.
        if bx_imm is not None and cx_imm and (o.disp & 0xFFFF) == cx_imm * 2:
            start, bound = bx_imm + cx_imm * (4 if add_bx_cx else 2), cx_imm
        else:
            start = o.disp & 0xFFFF
            if bound is None or listed:
                return None
        base = cs * 16
        arms = []
        for k in range(bound):
            a = base + ((start + 2 * k) & 0xFFFF)
            arms.append(self.img.u16(a))
        return arms

    def original_insns(self, cs, ip):
        """The game's instructions the mod's INT at CS:IP stands in for (its original bytes),
        decoded in place; none if it stands in for none."""
        orig = self.img.int_originals.get(cs * 16 + ip, b'')
        if not orig:
            return []
        b = cs * 16
        blob = bytearray(self.img.mem[b:b + 0x10000])
        blob[ip:ip + len(orig)] = orig
        d = Decoder(bytes(blob), base_offset=b)
        d.pos = ip
        out = []
        while d.pos < ip + len(orig):
            try:
                out.append(d.decode_one())
            except (IndexError, KeyError):
                break
        return out

    @staticmethod
    def before(seen, ip, n=10):
        """The N instructions before IP, by address, less the NOPs a mod's INT leaves after it (the
        rest of the bytes it stands in for): they pushed that INT out of the window."""
        return [seen[a] for a in sorted(seen) if a < ip and seen[a].mnemonic != 'nop'][-n:]

    @staticmethod
    def masked_index(prev):
        """The mask of the last `and di, mask` before a call through a table at DI, when nothing after it
        changes DI and it is a small table's (words: an odd mask, 3 to 3Fh); None otherwise."""
        for p in reversed(prev):
            m = p.mnemonic.split()[-1]                  # (less a `rep`)
            if m.startswith(('scas', 'stos', 'cmps', 'ins', 'popa')) or m in ('movsb', 'movsw', 'movsd'):
                return None                             # (these change DI without naming it)
            if m == 'xchg' and 'di' in repr(p.op2):
                return None
            if p.op1 and repr(p.op1) in ('di', 'edi') and m not in ('cmp', 'test', 'push'):
                mask = p.op2.disp & 0xFFFF if p.mnemonic == 'and' and p.op2 and p.op2.type in (
                    OpType.IMM8, OpType.IMM16) else 0
                return mask if 3 <= mask <= 0x3F and (mask & (mask + 1)) == 0 else None
        return None

    def is_code(self, cs, ip):
        """Does IP decode as an instruction, not as zeroed data (`00 00`, add [bx+si],al)?"""
        ins = self.decode_at(cs, ip)
        return bool(ins and ins.mnemonic != 'db' and ins.raw[:2] != b'\x00\x00')

    def body(self, lin, cs):
        ip0 = lin - cs * 16
        seen = {}
        tables = {}
        order = []
        work = [ip0]
        calls = set()
        while work:
            ip = work.pop()
            while ip not in seen:
                # Falling into another function's entry is not the end of this
                # one: the CPU runs on, so the code is decoded again here.
                ins = self.decode_at(cs, ip)
                if ins is None or ins.mnemonic == 'db':
                    break
                seen[ip] = ins
                order.append(ip)
                m, o = ins.mnemonic, ins.op1
                nxt = (ip + ins.length) & 0xFFFF
                if m in STOP:
                    break
                if m == 'int' and self.img.int_originals.get(cs * 16 + ip):
                    # The mod's INT stands in for the game's instructions, which its handler
                    # does itself: a jump among them (`or ax,ax / jnz`) is a way on the
                    # handler takes by moving the return address, so its target is code of
                    # this function too. Decode the original bytes in place for it.
                    orig = self.img.int_originals[cs * 16 + ip]
                    b = cs * 16
                    blob = bytearray(self.img.mem[b:b + 0x10000])
                    blob[ip:ip + len(orig)] = orig
                    d = Decoder(bytes(blob), base_offset=b)
                    d.pos = ip
                    while d.pos < ip + len(orig):
                        try:
                            oi = d.decode_one()
                        except (IndexError, KeyError):
                            break
                        oo = oi.op1
                        if oi.mnemonic in JCC or oi.mnemonic == 'jmp':
                            if oo and oo.type in (OpType.REL8, OpType.REL16):
                                work.append(oo.disp & 0xFFFF)
                        elif oi.mnemonic == 'call' and oo and oo.type == OpType.REL16:
                            calls.add(cs * 16 + (oo.disp & 0xFFFF))
                if m in JCC and o and o.type in (OpType.REL8, OpType.REL16):
                    t = o.disp & 0xFFFF
                    if cs * 16 + t in self.entries and t != ip0:
                        pass                                # conditional tail jump
                    else:
                        work.append(t)
                    ip = nxt
                    continue
                if m == 'jmp':
                    if o and o.type in (OpType.REL8, OpType.REL16):
                        t = o.disp & 0xFFFF
                        if cs * 16 + t in self.entries and t != ip0:
                            break
                        ip = t
                        continue
                    if o and o.type == OpType.FAR:
                        calls.add(self.far_lin(o.far_seg, o.disp))
                        break
                    prev = self.before(seen, ip, 20)            # (as many as jump_table looks at)
                    arms = self.jump_table(cs, prev, ins)
                    if arms:
                        tables[ip] = arms
                        work.extend(arms)
                    break
                if m == 'jmp far' or (m == 'call far' and o and o.type == OpType.MEM):
                    # `jmp far cs:[bx+table]`: a table of far pointers in the
                    # code segment (the sprite blitters pick a routine that
                    # way). Entries are read while they point into code.
                    if o and o.type == OpType.MEM and o.seg == 'cs' and o.base == 'bx' and not o.index:
                        a = cs * 16 + (o.disp & 0xFFFF)
                        for k in range(256):
                            off, sg = self.img.u16(a + 4 * k), self.img.u16(a + 4 * k + 2)
                            if sg not in self.code_segs or off >= self.code_segs[sg]:
                                break
                            calls.add(sg * 16 + off)
                    if m == 'jmp far':
                        break
                if (m == 'call' and o and o.type == OpType.MEM and o.base == 'di' and not o.index):
                    # `mov di, chars / mov cx, N / repne scasb / ... / call [di+table]`: a table of N
                    # near routines in this segment, picked by a character (the run-time's printf,
                    # its %d and %s handlers; DS is CS there). Seeded while they decode as code.
                    prev = self.before(seen, ip)
                    n = [p.op2.disp for p in prev if p.mnemonic == 'mov' and p.op1 and repr(p.op1) == 'cx'
                         and p.op2 and p.op2.type == OpType.IMM16]
                    if n and 0 < n[-1] <= 32 and any(p.mnemonic.startswith('repne') or p.prefix.startswith('rep') for p in prev):
                        for k in range(n[-1]):
                            t = self.img.u16(cs * 16 + ((o.disp + 2 * k) & 0xFFFF))
                            ins2 = self.decode_at(cs, t)
                            if ins2 and ins2.mnemonic != 'db':
                                calls.add(cs * 16 + t)
                    # `and di, 2N-2 / ... / call [di+table]`: the mask is the bound (the text printer's
                    # four ways to set a line, "%P"; found by ElWardoLoco's Preserver Decomp, 2026-12-24).
                    if prev and self.masked_index(prev):
                        for k in range(0, self.masked_index(prev) + 1, 2):
                            t = self.img.u16(cs * 16 + ((o.disp + k) & 0xFFFF))
                            if self.is_code(cs, t):
                                calls.add(cs * 16 + t)
                if m == 'call' and o and o.type == OpType.REL16:
                    calls.add(cs * 16 + (o.disp & 0xFFFF))
                elif m == 'call' and o and o.type == OpType.FAR:
                    calls.add(self.far_lin(o.far_seg, o.disp))
                ip = nxt
        # `mov dx, imm16 ... mov ah, 25h / int 21h`: an interrupt handler being
        # installed (the sound drivers hook their IRQ that way). Every
        # `mov dx, imm` in a function that calls DOS is seeded if it decodes.
        if any(i.mnemonic == 'int' and i.op1 and i.op1.disp == 0x21 for i in seen.values()):
            for i in seen.values():
                if (i.mnemonic == 'mov' and i.op1 and repr(i.op1) == 'dx' and i.op2
                        and i.op2.type == OpType.IMM16):
                    t = i.op2.disp & 0xFFFF
                    ins = self.decode_at(cs, t)
                    # (`00 00`, add [bx+si],al, is how zeroed data decodes; a
                    # real add is code: the mod's helper opens a handler with one)
                    if ins and ins.mnemonic != 'db' and not (ins.mnemonic == 'add' and ins.raw[:1] == b'\x00') and t < 0xFFF0:
                        calls.add(cs * 16 + t)
        # `mov reg, imm16 ... call reg` / `jmp reg`: the immediate is a routine
        # in this segment (Borland's run-time picks helpers that way). Only
        # immediates that decode as code, and only when the function calls or
        # jumps through a register at all.
        if any(i.mnemonic in ('call', 'jmp') and i.op1 and i.op1.type == OpType.REG16
               for i in seen.values()):
            for i in seen.values():
                if (i.mnemonic == 'mov' and i.op1 and i.op1.type == OpType.REG16 and i.op2
                        and i.op2.type == OpType.IMM16 and repr(i.op1) in ('bx', 'ax', 'si', 'di', 'dx', 'cx')):
                    t = i.op2.disp & 0xFFFF
                    ins = self.decode_at(cs, t)
                    # (`00 00`, add [bx+si],al, is how zeroed data decodes; a
                    # real add is code: the mod's helper opens a handler with one)
                    if ins and ins.mnemonic != 'db' and not (ins.mnemonic == 'add' and ins.raw[:1] == b'\x00') and t < 0xFFF0:
                        calls.add(cs * 16 + t)
        # `mov ax, imm16 / push cs / push ax`: a far pointer to a routine of this segment, handed to a
        # callee (the sound library gives the sample driver the routine to call when a part has ended).
        for ip, i in seen.items():
            if (i.mnemonic == 'mov' and i.op1 and repr(i.op1) == 'ax' and i.op2 and i.op2.type == OpType.IMM16
                    and self.img.mem[cs * 16 + ip + i.length:cs * 16 + ip + i.length + 2] == b'\x0E\x50'
                    and self.is_code(cs, i.op2.disp & 0xFFFF)):
                calls.add(cs * 16 + (i.op2.disp & 0xFFFF))
        return dict(cs=cs, ips=sorted(seen), tables=tables), calls

    def run(self, misses=()):
        self.seed_static()
        tail_data = (self.img.layout.get('tsr') or {}).get('tail_data_start')
        for a in misses:
            if a != tail_data:
                self.seed(a, None, 'miss')
        # Entries keep appearing (calls found inside bodies), and a new entry
        # can cut an earlier body short, so iterate until nothing changes.
        while True:
            before = len(self.entries)
            self.funcs = {}
            for lin in sorted(self.entries):
                cs = self.entries[lin]
                f, calls = self.body(lin, cs)
                self.funcs[lin] = f
                for c in calls:
                    self.seed(c, None, 'call')
            if len(self.entries) == before:
                return self.funcs


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('build', nargs='?', default='build/ds1')
    ap.add_argument('--every-switch', action='store_true',
                    help="fail when a switch's arms were not read (the build scripts; a player's builder only says so)")
    a = ap.parse_args(argv)
    img = Image(a.build)
    misses = []
    mp = os.path.join(a.build, 'misses.txt')
    if os.path.exists(mp):
        misses = [int(x, 16) for x in open(mp).read().split() if x.strip()]
    # An address where the image holds only zeros is no routine: old lists, moved from release to release,
    # name some in empty data, and `00 00` decodes (add [bx+si],al). Four of them made the mod's biggest
    # routines by far, 830 KB of C the largest, and most of a first build's slowest files (2026-12-27).
    empty = [m for m in misses if img.mem[m:m + EMPTY] == bytes(EMPTY)]
    if empty:
        misses = [m for m in misses if m not in empty]
        print(f'  {len(empty)} of the lists\' addresses hold only zeros, skipped: ' + ' '.join(f'{m:05X}' for m in empty))
    decoded = {}
    if img.layout.get('tsr') and misses:
        # With the mod's helper, a miss inside another function's code was a
        # return the helper sent the game on with (recomp_return), not an
        # entry: as an entry it would cut that function short and be called
        # as a function. Find the bodies without the misses first.
        first = Finder(img, decoded)
        inside = {v['cs'] * 16 + ip for v in first.run(()).values() for ip in v['ips'][1:]}
        # (the helper's own continuations, reached by far returns, do sit inside its routines)
        misses = [m for m in misses if m not in inside or not (m < 0xA0000 or m >= 0xC0000)]
    f = Finder(img, decoded)
    funcs = f.run(misses)
    out = {f'{k:05X}': dict(v, tables={str(i): t for i, t in v['tables'].items()},
                            why=f.why.get(k, '')) for k, v in sorted(funcs.items())}
    json.dump(out, open(os.path.join(a.build, 'functions.json'), 'w'))
    from collections import Counter
    why = Counter(f.why[k] for k in funcs)
    n_ins = sum(len(v['ips']) for v in funcs.values())
    print(f'{len(funcs)} functions, {n_ins} instructions, '
          f'{sum(len(v["tables"]) for v in funcs.values())} jump tables')
    print('  entries by source:', dict(why))
    unread = f.unread_switches()
    for at, lin in sorted(unread.items()):
        print(f"  the switch at {at:05X} (in {lin:05X}): its arms were not read, so the program would end there")
    return 1 if unread and a.every_switch else 0


if __name__ == '__main__':
    sys.exit(main())

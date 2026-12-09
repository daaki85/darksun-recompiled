/*
 * module_fast.h - cpu.h's hottest helpers written out inline, for the game modules (dsmodule.h).
 *
 * TinyCC, which compiles the modules on the player's machine, inlines nothing: with cpu.h as it
 * is, every push16 is a call to mem_write16, two to mem_write8, each a call to seg_off and to the
 * VGA's hook (through the module's stub and the program's table), and every flags_add16 a call to
 * set_szp16 and parity8; the game ran at a seventh of GCC's speed and the intro's films fell
 * behind. These macros do exactly what cpu.h's functions do (the same flags, the same hooks: the
 * VGA's window at A0000, and a write to the address DS_WATCH names), with the common case written
 * out. Each argument is read once; each temporary has a name of its own, so they nest.
 * Included by runtime.h, after cpu.h, under DS_MODULE only: the program itself keeps cpu.h's.
 */
#ifndef DS_MODULE_FAST_H
#define DS_MODULE_FAST_H

extern uint32_t *ds_watch;
extern uint8_t ds_parity[256];                 /* FLAG_PF for a byte with an even number of bits set */
uint8_t ds_mem_read8_slow(CPU *cpu, uint32_t a);
void ds_mem_write8_slow(CPU *cpu, uint32_t a, uint8_t v);
uint16_t ds_mem_read16_slow(CPU *cpu, uint16_t s, uint16_t o);
void ds_mem_write16_slow(CPU *cpu, uint16_t s, uint16_t o, uint16_t v);
uint32_t ds_mem_read32_slow(CPU *cpu, uint16_t s, uint16_t o);
void ds_mem_write32_slow(CPU *cpu, uint16_t s, uint16_t o, uint32_t v);

/* ---- memory ----
 * The common case is one load or store of the whole word; the rest (a word that wraps at the
 * segment's end, one that touches the VGA's window or the watched address) goes to the stubs'
 * byte-by-byte functions (module_stubs.c), which do what cpu.h does. The tests are comparisons
 * joined with `|`, not `||`: TinyCC makes each a setcc, not a branch. */
#if defined(__GNUC__) && !defined(__TINYC__)
typedef uint16_t ds_u16 __attribute__((aligned(1), may_alias));
typedef uint32_t ds_u32 __attribute__((aligned(1), may_alias));
#else
typedef uint16_t ds_u16;                       /* (x86: any alignment) */
typedef uint32_t ds_u32;
#endif
#define DS_VGA(a)  ((uint32_t)((a) - 0xA0000u) < 0x10000u)
#define DS_VGA2(a) ((uint32_t)((a) - 0x9FFFFu) < 0x10001u)          /* a or a+1 in the window */
#define DS_VGA4(a) ((uint32_t)((a) - 0x9FFFDu) < 0x10003u)          /* a..a+3 */
#define DS_W(a)    ((uint32_t)((a) - (*ds_watch & ~1u)) < 2u)       /* a in the watched word */
#define DS_W2(a)   ((uint32_t)((a) + 1u - (*ds_watch & ~1u)) < 3u)
#define DS_W4(a)   ((uint32_t)((a) + 3u - (*ds_watch & ~1u)) < 5u)
#define DS_SEGOFF(s, o) DS_LIN((uint16_t)(s), (uint16_t)(o))     /* (code_names.h: a module's name is its code) */

#define mem_read8(c, s, o) ({ uint32_t ds__s8 = (uint16_t)(s), ds__a8 = DS_LIN(ds__s8, (uint16_t)(o)); \
    DS_VGA(ds__a8) ? ds_mem_read8_slow((c), ds__a8) : (c)->mem[ds__a8]; })
#define mem_write8(c, s, o, v) ({ uint32_t ds__sw8 = (uint16_t)(s), ds__aw8 = DS_LIN(ds__sw8, (uint16_t)(o)); uint32_t ds__vw8 = (uint8_t)(v); \
    if (DS_VGA(ds__aw8) | DS_W(ds__aw8)) ds_mem_write8_slow((c), ds__aw8, (uint8_t)ds__vw8); \
    else (c)->mem[ds__aw8] = (uint8_t)ds__vw8; (void)0; })
#define mem_read16(c, s, o) ({ uint32_t ds__s16 = (uint16_t)(s), ds__o16 = (uint16_t)(o), ds__a16 = DS_LIN(ds__s16, ds__o16); \
    ((ds__o16 == 0xFFFFu) | DS_VGA2(ds__a16)) ? ds_mem_read16_slow((c), (uint16_t)ds__s16, (uint16_t)ds__o16) \
        : *(ds_u16 *)((c)->mem + ds__a16); })
#define mem_write16(c, s, o, v) ({ uint32_t ds__sw16 = (uint16_t)(s), ds__ow16 = (uint16_t)(o), ds__vw16 = (uint16_t)(v); \
    uint32_t ds__aw16 = DS_LIN(ds__sw16, ds__ow16); \
    if ((ds__ow16 == 0xFFFFu) | DS_VGA2(ds__aw16) | DS_W2(ds__aw16)) \
        ds_mem_write16_slow((c), (uint16_t)ds__sw16, (uint16_t)ds__ow16, (uint16_t)ds__vw16); \
    else *(ds_u16 *)((c)->mem + ds__aw16) = (uint16_t)ds__vw16; (void)0; })
#define mem_read32(c, s, o) ({ uint32_t ds__s32 = (uint16_t)(s), ds__o32 = (uint16_t)(o), ds__a32 = DS_LIN(ds__s32, ds__o32); \
    ((ds__o32 > 0xFFFCu) | DS_VGA4(ds__a32)) ? ds_mem_read32_slow((c), (uint16_t)ds__s32, (uint16_t)ds__o32) \
        : *(ds_u32 *)((c)->mem + ds__a32); })
#define mem_write32(c, s, o, v) ({ uint32_t ds__sw32 = (uint16_t)(s), ds__ow32 = (uint16_t)(o), ds__vw32 = (v); \
    uint32_t ds__aw32 = DS_LIN(ds__sw32, ds__ow32); \
    if ((ds__ow32 > 0xFFFCu) | DS_VGA4(ds__aw32) | DS_W4(ds__aw32)) \
        ds_mem_write32_slow((c), (uint16_t)ds__sw32, (uint16_t)ds__ow32, ds__vw32); \
    else *(ds_u32 *)((c)->mem + ds__aw32) = ds__vw32; (void)0; })

/* ---- the stack (the value is worked out before SP moves, as `push sp` needs) ---- */
#define push16(c, v) ({ uint32_t ds__vp16 = (uint16_t)(v); (c)->sp -= 2; \
    mem_write16((c), (c)->ss, (c)->sp, ds__vp16); (void)0; })
#define pop16(c) ({ uint32_t ds__vq16 = mem_read16((c), (c)->ss, (c)->sp); (c)->sp += 2; (uint16_t)ds__vq16; })
#define push32(c, v) ({ uint32_t ds__vp32 = (v); (c)->sp = (uint16_t)((c)->sp - 4); \
    mem_write32((c), (c)->ss, (c)->sp, ds__vp32); (void)0; })
#define pop32(c) ({ uint32_t ds__vq32 = mem_read32((c), (c)->ss, (c)->sp); (c)->sp = (uint16_t)((c)->sp + 4); ds__vq32; })

/* ---- the flags ----
 * Branch-free: TinyCC compiles `x ? FLAG : 0` to a chain of jumps, but a shift, a mask and a
 * comparison used as a value (setcc) straight. CF is bit 0, AF bit 4, ZF bit 6, SF bit 7, OF bit
 * 11; PF comes from ds_parity. The CPU argument is always the translated code's `cpu`: read as it
 * is, without a temporary (TinyCC keeps every temporary in memory). */
#define DS_ARITH (FLAG_CF | FLAG_OF | FLAG_AF | FLAG_SF | FLAG_ZF | FLAG_PF)
#define DS_SZP (FLAG_SF | FLAG_ZF | FLAG_PF)
#define DS_ZF(r)    ((uint32_t)((r) == 0) << 6)
#define DS_SZP8(r)  (DS_ZF(r) | ((r) & 0x80u) | ds_parity[(uint8_t)(r)])
#define DS_SZP16(r) (DS_ZF(r) | (((r) >> 8) & 0x80u) | ds_parity[(uint8_t)(r)])
#define DS_SZP32(r) (DS_ZF(r) | (((r) >> 24) & 0x80u) | ds_parity[(uint8_t)(r)])
#define DS_AF(a, b, r) (((a) ^ (b) ^ (r)) & 0x10u)

#define flags_add8(c, x, y) ({ uint32_t ds__fa = (uint8_t)(x), ds__fb = (uint8_t)(y), ds__fw = ds__fa + ds__fb; \
    uint32_t ds__fr = ds__fw & 0xFFu; \
    (c)->flags = (uint16_t)(((c)->flags & ~DS_ARITH) | ((ds__fw >> 8) & 1u) \
        | ((~(ds__fa ^ ds__fb) & (ds__fa ^ ds__fr) & 0x80u) << 4) | DS_AF(ds__fa, ds__fb, ds__fr) | DS_SZP8(ds__fr)); \
    (uint8_t)ds__fr; })
#define flags_add16(c, x, y) ({ uint32_t ds__fa = (uint16_t)(x), ds__fb = (uint16_t)(y), ds__fw = ds__fa + ds__fb; \
    uint32_t ds__fr = ds__fw & 0xFFFFu; \
    (c)->flags = (uint16_t)(((c)->flags & ~DS_ARITH) | (ds__fw >> 16) \
        | ((~(ds__fa ^ ds__fb) & (ds__fa ^ ds__fr) & 0x8000u) >> 4) | DS_AF(ds__fa, ds__fb, ds__fr) | DS_SZP16(ds__fr)); \
    (uint16_t)ds__fr; })
#define flags_sub8(c, x, y) ({ uint32_t ds__fa = (uint8_t)(x), ds__fb = (uint8_t)(y), ds__fw = ds__fa - ds__fb; \
    uint32_t ds__fr = ds__fw & 0xFFu; \
    (c)->flags = (uint16_t)(((c)->flags & ~DS_ARITH) | (ds__fw >> 31) \
        | (((ds__fa ^ ds__fb) & (ds__fa ^ ds__fr) & 0x80u) << 4) | DS_AF(ds__fa, ds__fb, ds__fr) | DS_SZP8(ds__fr)); \
    (uint8_t)ds__fr; })
#define flags_sub16(c, x, y) ({ uint32_t ds__fa = (uint16_t)(x), ds__fb = (uint16_t)(y), ds__fw = ds__fa - ds__fb; \
    uint32_t ds__fr = ds__fw & 0xFFFFu; \
    (c)->flags = (uint16_t)(((c)->flags & ~DS_ARITH) | (ds__fw >> 31) \
        | (((ds__fa ^ ds__fb) & (ds__fa ^ ds__fr) & 0x8000u) >> 4) | DS_AF(ds__fa, ds__fb, ds__fr) | DS_SZP16(ds__fr)); \
    (uint16_t)ds__fr; })
#define flags_cmp8(c, x, y)  ((void)flags_sub8((c), (x), (y)))
#define flags_cmp16(c, x, y) ((void)flags_sub16((c), (x), (y)))
#define flags_logic8(c, r) ({ uint32_t ds__fr = (uint8_t)(r); \
    (c)->flags = (uint16_t)(((c)->flags & ~(FLAG_CF | FLAG_OF | DS_SZP)) | DS_SZP8(ds__fr)); (void)0; })
#define flags_logic16(c, r) ({ uint32_t ds__fr = (uint16_t)(r); \
    (c)->flags = (uint16_t)(((c)->flags & ~(FLAG_CF | FLAG_OF | DS_SZP)) | DS_SZP16(ds__fr)); (void)0; })
#define flags_shift8(c, r) ({ uint32_t ds__fr = (uint8_t)(r); \
    (c)->flags = (uint16_t)(((c)->flags & ~DS_SZP) | DS_SZP8(ds__fr)); (void)0; })
#define flags_shift16(c, r) ({ uint32_t ds__fr = (uint16_t)(r); \
    (c)->flags = (uint16_t)(((c)->flags & ~DS_SZP) | DS_SZP16(ds__fr)); (void)0; })
#define flags_add32(c, x, y) ({ uint32_t ds__fa = (x), ds__fb = (y); uint64_t ds__fw = (uint64_t)ds__fa + ds__fb; \
    uint32_t ds__fr = (uint32_t)ds__fw; \
    (c)->flags = (uint16_t)(((c)->flags & ~DS_ARITH) | (uint32_t)(ds__fw >> 32) \
        | ((~(ds__fa ^ ds__fb) & (ds__fa ^ ds__fr) & 0x80000000u) >> 20) | DS_AF(ds__fa, ds__fb, ds__fr) | DS_SZP32(ds__fr)); \
    ds__fr; })
#define flags_sub32(c, x, y) ({ uint32_t ds__fa = (x), ds__fb = (y); uint32_t ds__fr = ds__fa - ds__fb; \
    (c)->flags = (uint16_t)(((c)->flags & ~DS_ARITH) | (uint32_t)(ds__fa < ds__fb) \
        | (((ds__fa ^ ds__fb) & (ds__fa ^ ds__fr) & 0x80000000u) >> 20) | DS_AF(ds__fa, ds__fb, ds__fr) | DS_SZP32(ds__fr)); \
    ds__fr; })
#define flags_cmp32(c, x, y) ((void)flags_sub32((c), (x), (y)))
#define flags_logic32(c, r) ({ uint32_t ds__fr = (r); \
    (c)->flags = (uint16_t)(((c)->flags & ~(FLAG_CF | FLAG_OF | DS_SZP)) | DS_SZP32(ds__fr)); (void)0; })
#define flags_shift32(c, r) ({ uint32_t ds__fr = (r); \
    (c)->flags = (uint16_t)(((c)->flags & ~DS_SZP) | DS_SZP32(ds__fr)); (void)0; })

/* ---- the flag tests and conditions: 0 or 1, by shifts ---- */
#define cf(c) ((c)->flags & 1u)
#define pf(c) (((c)->flags >> 2) & 1u)
#define af(c) (((c)->flags >> 4) & 1u)
#define zf(c) (((c)->flags >> 6) & 1u)
#define sf(c) (((c)->flags >> 7) & 1u)
#define df(c) (((c)->flags >> 10) & 1u)
#define of(c) (((c)->flags >> 11) & 1u)
#define DS_LT(c) ((((c)->flags >> 7) ^ ((c)->flags >> 11)) & 1u)      /* SF != OF */
#define cc_o(c)  of(c)
#define cc_no(c) (of(c) ^ 1u)
#define cc_b(c)  cf(c)
#define cc_ae(c) (cf(c) ^ 1u)
#define cc_e(c)  zf(c)
#define cc_ne(c) (zf(c) ^ 1u)
#define cc_be(c) (((c)->flags & (FLAG_CF | FLAG_ZF)) != 0)
#define cc_a(c)  (((c)->flags & (FLAG_CF | FLAG_ZF)) == 0)
#define cc_s(c)  sf(c)
#define cc_ns(c) (sf(c) ^ 1u)
#define cc_p(c)  pf(c)
#define cc_np(c) (pf(c) ^ 1u)
#define cc_l(c)  DS_LT(c)
#define cc_ge(c) (DS_LT(c) ^ 1u)
#define cc_le(c) (zf(c) | DS_LT(c))
#define cc_g(c)  ((zf(c) | DS_LT(c)) ^ 1u)

#endif

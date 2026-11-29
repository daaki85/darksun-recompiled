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

/* ---- memory ---- */
#define DS_VGA(a) ((uint32_t)((a) - 0xA0000u) < 0x10000u)
#define DS_HOOK_W(a) (DS_VGA(a) || (((a) ^ *ds_watch) & ~1u) == 0)
#define mem_read8(c, s, o) ({ CPU *ds__c8 = (c); uint32_t ds__a8 = SEG_OFF((s), (o)); \
    DS_VGA(ds__a8) ? ds_mem_read8_slow(ds__c8, ds__a8) : ds__c8->mem[ds__a8]; })
#define mem_read16(c, s, o) ({ CPU *ds__c16 = (c); uint16_t ds__s16 = (s), ds__o16 = (o); \
    uint32_t ds__a16 = SEG_OFF(ds__s16, ds__o16), ds__b16 = SEG_OFF(ds__s16, (uint16_t)(ds__o16 + 1)); \
    (DS_VGA(ds__a16) || DS_VGA(ds__b16)) \
        ? (uint16_t)(ds_mem_read8_slow(ds__c16, ds__a16) | (ds_mem_read8_slow(ds__c16, ds__b16) << 8)) \
        : (uint16_t)(ds__c16->mem[ds__a16] | (ds__c16->mem[ds__b16] << 8)); })
#define mem_write8(c, s, o, v) ({ CPU *ds__cw8 = (c); uint32_t ds__aw8 = SEG_OFF((s), (o)); uint8_t ds__vw8 = (uint8_t)(v); \
    if (DS_HOOK_W(ds__aw8)) ds_mem_write8_slow(ds__cw8, ds__aw8, ds__vw8); else ds__cw8->mem[ds__aw8] = ds__vw8; (void)0; })
#define mem_write16(c, s, o, v) ({ CPU *ds__cw16 = (c); uint16_t ds__sw16 = (s), ds__ow16 = (o), ds__vw16 = (uint16_t)(v); \
    uint32_t ds__aw16 = SEG_OFF(ds__sw16, ds__ow16), ds__bw16 = SEG_OFF(ds__sw16, (uint16_t)(ds__ow16 + 1)); \
    if (DS_HOOK_W(ds__aw16) || DS_HOOK_W(ds__bw16)) { \
        ds_mem_write8_slow(ds__cw16, ds__aw16, (uint8_t)(ds__vw16 & 0xFF)); \
        ds_mem_write8_slow(ds__cw16, ds__bw16, (uint8_t)(ds__vw16 >> 8)); \
    } else { ds__cw16->mem[ds__aw16] = (uint8_t)(ds__vw16 & 0xFF); ds__cw16->mem[ds__bw16] = (uint8_t)(ds__vw16 >> 8); } (void)0; })
#define mem_read32(c, s, o) ({ CPU *ds__c32 = (c); uint16_t ds__s32 = (s), ds__o32 = (o); \
    uint32_t ds__lo32 = mem_read16(ds__c32, ds__s32, ds__o32); \
    uint32_t ds__hi32 = mem_read16(ds__c32, ds__s32, (uint16_t)(ds__o32 + 2)); ds__lo32 | (ds__hi32 << 16); })
#define mem_write32(c, s, o, v) ({ CPU *ds__cw32 = (c); uint16_t ds__sw32 = (s), ds__ow32 = (o); uint32_t ds__vw32 = (v); \
    mem_write16(ds__cw32, ds__sw32, ds__ow32, (uint16_t)(ds__vw32 & 0xFFFF)); \
    mem_write16(ds__cw32, ds__sw32, (uint16_t)(ds__ow32 + 2), (uint16_t)(ds__vw32 >> 16)); (void)0; })

/* ---- the stack ---- */
#define push16(c, v) ({ CPU *ds__cp16 = (c); uint16_t ds__vp16 = (uint16_t)(v); \
    ds__cp16->sp -= 2; mem_write16(ds__cp16, ds__cp16->ss, ds__cp16->sp, ds__vp16); (void)0; })
#define pop16(c) ({ CPU *ds__cq16 = (c); uint16_t ds__vq16 = mem_read16(ds__cq16, ds__cq16->ss, ds__cq16->sp); \
    ds__cq16->sp += 2; ds__vq16; })
#define push32(c, v) ({ CPU *ds__cp32 = (c); uint32_t ds__vp32 = (v); \
    ds__cp32->sp = (uint16_t)(ds__cp32->sp - 4); \
    mem_write16(ds__cp32, ds__cp32->ss, ds__cp32->sp, (uint16_t)(ds__vp32 & 0xFFFF)); \
    mem_write16(ds__cp32, ds__cp32->ss, (uint16_t)(ds__cp32->sp + 2), (uint16_t)(ds__vp32 >> 16)); (void)0; })
#define pop32(c) ({ CPU *ds__cq32 = (c); uint32_t ds__lq32 = mem_read16(ds__cq32, ds__cq32->ss, ds__cq32->sp); \
    uint32_t ds__hq32 = mem_read16(ds__cq32, ds__cq32->ss, (uint16_t)(ds__cq32->sp + 2)); \
    ds__cq32->sp = (uint16_t)(ds__cq32->sp + 4); ds__lq32 | (ds__hq32 << 16); })

/* ---- the flags ---- */
#define DS_ARITH (FLAG_CF | FLAG_OF | FLAG_AF | FLAG_SF | FLAG_ZF | FLAG_PF)
#define DS_SZP (FLAG_SF | FLAG_ZF | FLAG_PF)
#define DS_SZP8(r)  (((r) == 0 ? FLAG_ZF : 0) | (((r) & 0x80u) ? FLAG_SF : 0) | ds_parity[(uint8_t)(r)])
#define DS_SZP16(r) (((r) == 0 ? FLAG_ZF : 0) | (((r) & 0x8000u) ? FLAG_SF : 0) | ds_parity[(uint8_t)(r)])
#define DS_SZP32(r) (((r) == 0 ? FLAG_ZF : 0) | (((r) & 0x80000000u) ? FLAG_SF : 0) | ds_parity[(uint8_t)(r)])

#define flags_add8(c, x, y) ({ CPU *ds__fc = (c); uint8_t ds__fa = (x), ds__fb = (y); \
    uint16_t ds__fw = (uint16_t)ds__fa + ds__fb; uint8_t ds__fr = (uint8_t)ds__fw; \
    ds__fc->flags = (uint16_t)((ds__fc->flags & ~DS_ARITH) | (ds__fw > 0xFF ? FLAG_CF : 0) \
        | (((~(ds__fa ^ ds__fb)) & (ds__fa ^ ds__fr)) & 0x80 ? FLAG_OF : 0) \
        | ((ds__fa ^ ds__fb ^ ds__fr) & 0x10 ? FLAG_AF : 0) | DS_SZP8(ds__fr)); ds__fr; })
#define flags_add16(c, x, y) ({ CPU *ds__fc = (c); uint16_t ds__fa = (x), ds__fb = (y); \
    uint32_t ds__fw = (uint32_t)ds__fa + ds__fb; uint16_t ds__fr = (uint16_t)ds__fw; \
    ds__fc->flags = (uint16_t)((ds__fc->flags & ~DS_ARITH) | (ds__fw > 0xFFFF ? FLAG_CF : 0) \
        | (((~(ds__fa ^ ds__fb)) & (ds__fa ^ ds__fr)) & 0x8000 ? FLAG_OF : 0) \
        | ((ds__fa ^ ds__fb ^ ds__fr) & 0x10 ? FLAG_AF : 0) | DS_SZP16(ds__fr)); ds__fr; })
#define flags_sub8(c, x, y) ({ CPU *ds__fc = (c); uint8_t ds__fa = (x), ds__fb = (y); \
    uint8_t ds__fr = (uint8_t)(ds__fa - ds__fb); \
    ds__fc->flags = (uint16_t)((ds__fc->flags & ~DS_ARITH) | (ds__fa < ds__fb ? FLAG_CF : 0) \
        | (((ds__fa ^ ds__fb) & (ds__fa ^ ds__fr)) & 0x80 ? FLAG_OF : 0) \
        | ((ds__fa ^ ds__fb ^ ds__fr) & 0x10 ? FLAG_AF : 0) | DS_SZP8(ds__fr)); ds__fr; })
#define flags_sub16(c, x, y) ({ CPU *ds__fc = (c); uint16_t ds__fa = (x), ds__fb = (y); \
    uint16_t ds__fr = (uint16_t)(ds__fa - ds__fb); \
    ds__fc->flags = (uint16_t)((ds__fc->flags & ~DS_ARITH) | (ds__fa < ds__fb ? FLAG_CF : 0) \
        | (((ds__fa ^ ds__fb) & (ds__fa ^ ds__fr)) & 0x8000 ? FLAG_OF : 0) \
        | ((ds__fa ^ ds__fb ^ ds__fr) & 0x10 ? FLAG_AF : 0) | DS_SZP16(ds__fr)); ds__fr; })
#define flags_cmp8(c, x, y)  ((void)flags_sub8((c), (x), (y)))
#define flags_cmp16(c, x, y) ((void)flags_sub16((c), (x), (y)))
#define flags_logic8(c, r) ({ CPU *ds__fc = (c); uint8_t ds__fr = (r); \
    ds__fc->flags = (uint16_t)((ds__fc->flags & ~(FLAG_CF | FLAG_OF | DS_SZP)) | DS_SZP8(ds__fr)); (void)0; })
#define flags_logic16(c, r) ({ CPU *ds__fc = (c); uint16_t ds__fr = (r); \
    ds__fc->flags = (uint16_t)((ds__fc->flags & ~(FLAG_CF | FLAG_OF | DS_SZP)) | DS_SZP16(ds__fr)); (void)0; })
#define flags_shift8(c, r) ({ CPU *ds__fc = (c); uint8_t ds__fr = (r); \
    ds__fc->flags = (uint16_t)((ds__fc->flags & ~DS_SZP) | DS_SZP8(ds__fr)); (void)0; })
#define flags_shift16(c, r) ({ CPU *ds__fc = (c); uint16_t ds__fr = (r); \
    ds__fc->flags = (uint16_t)((ds__fc->flags & ~DS_SZP) | DS_SZP16(ds__fr)); (void)0; })
#define flags_add32(c, x, y) ({ CPU *ds__fc = (c); uint32_t ds__fa = (x), ds__fb = (y); \
    uint64_t ds__fw = (uint64_t)ds__fa + ds__fb; uint32_t ds__fr = (uint32_t)ds__fw; \
    ds__fc->flags = (uint16_t)((ds__fc->flags & ~DS_ARITH) | (ds__fw > 0xFFFFFFFFu ? FLAG_CF : 0) \
        | (((~(ds__fa ^ ds__fb)) & (ds__fa ^ ds__fr)) & 0x80000000u ? FLAG_OF : 0) \
        | ((ds__fa ^ ds__fb ^ ds__fr) & 0x10 ? FLAG_AF : 0) | DS_SZP32(ds__fr)); ds__fr; })
#define flags_sub32(c, x, y) ({ CPU *ds__fc = (c); uint32_t ds__fa = (x), ds__fb = (y); \
    uint32_t ds__fr = ds__fa - ds__fb; \
    ds__fc->flags = (uint16_t)((ds__fc->flags & ~DS_ARITH) | (ds__fa < ds__fb ? FLAG_CF : 0) \
        | (((ds__fa ^ ds__fb) & (ds__fa ^ ds__fr)) & 0x80000000u ? FLAG_OF : 0) \
        | ((ds__fa ^ ds__fb ^ ds__fr) & 0x10 ? FLAG_AF : 0) | DS_SZP32(ds__fr)); ds__fr; })
#define flags_cmp32(c, x, y) ((void)flags_sub32((c), (x), (y)))
#define flags_logic32(c, r) ({ CPU *ds__fc = (c); uint32_t ds__fr = (r); \
    ds__fc->flags = (uint16_t)((ds__fc->flags & ~(FLAG_CF | FLAG_OF | DS_SZP)) | DS_SZP32(ds__fr)); (void)0; })
#define flags_shift32(c, r) ({ CPU *ds__fc = (c); uint32_t ds__fr = (r); \
    ds__fc->flags = (uint16_t)((ds__fc->flags & ~DS_SZP) | DS_SZP32(ds__fr)); (void)0; })

/* ---- the flag tests and conditions ---- */
#define DS_F(c, f) ((((c)->flags) & (f)) != 0)
#define cf(c) DS_F((c), FLAG_CF)
#define zf(c) DS_F((c), FLAG_ZF)
#define sf(c) DS_F((c), FLAG_SF)
#define of(c) DS_F((c), FLAG_OF)
#define pf(c) DS_F((c), FLAG_PF)
#define af(c) DS_F((c), FLAG_AF)
#define df(c) DS_F((c), FLAG_DF)
#define cc_o(c)  of(c)
#define cc_no(c) (!of(c))
#define cc_b(c)  cf(c)
#define cc_ae(c) (!cf(c))
#define cc_e(c)  zf(c)
#define cc_ne(c) (!zf(c))
#define cc_be(c) ((((c)->flags) & (FLAG_CF | FLAG_ZF)) != 0)
#define cc_a(c)  ((((c)->flags) & (FLAG_CF | FLAG_ZF)) == 0)
#define cc_s(c)  sf(c)
#define cc_ns(c) (!sf(c))
#define cc_p(c)  pf(c)
#define cc_np(c) (!pf(c))
#define cc_l(c)  ({ uint16_t ds__fl = (c)->flags; ((ds__fl & FLAG_SF) != 0) != ((ds__fl & FLAG_OF) != 0); })
#define cc_ge(c) ({ uint16_t ds__fl = (c)->flags; ((ds__fl & FLAG_SF) != 0) == ((ds__fl & FLAG_OF) != 0); })
#define cc_le(c) ({ uint16_t ds__fl = (c)->flags; (ds__fl & FLAG_ZF) != 0 || ((ds__fl & FLAG_SF) != 0) != ((ds__fl & FLAG_OF) != 0); })
#define cc_g(c)  ({ uint16_t ds__fl = (c)->flags; (ds__fl & FLAG_ZF) == 0 && ((ds__fl & FLAG_SF) != 0) == ((ds__fl & FLAG_OF) != 0); })

#endif

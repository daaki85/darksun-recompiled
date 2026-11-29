/* Where the interrupt table points a vector nobody took. Our handler stub for vector V lies at
 * linear F000:FE00 + V (runtime.h's BIOS_VEC_OFF; dispatch.c catches it by linear address). The
 * table names vectors 20h and up F002:FDE0 + V, the same byte, because the segment's low byte
 * matters to the game: leaving the slave pens for the sewers, SL removes a party figure whose
 * animation pointer is null and walks "frames" of 8 bytes through the table from 0000:0000 until
 * one has bit 1 set in its third byte, the low byte of a vector's segment. Under DOS the game's
 * own and DOS's segments soon give one; F000's 00 never did, and the program hung on PLEASE WAIT
 * (2026-11-29). The first 32 vectors keep F000: the mod's Loader knows the guest's memory by
 * most of them pointing there (dsloader/guestmem.py, _looks_like_ivt). */
#define IVT_STUB_SEG(v) ((unsigned)(v) < 0x20u ? BIOS_SEG : 0xF002u)
#define IVT_STUB_OFF(v) ((unsigned)(v) < 0x20u ? BIOS_VEC_OFF + (unsigned)(v) : BIOS_VEC_OFF - 0x20u + (unsigned)(v))

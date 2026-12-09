/*
 * code_names.h - the overlay modules' code, named apart from the game's memory.
 *
 * Under DOS the game's overlays share a 33 KB buffer in conventional memory. Here every module is
 * translated, so all of them stay loaded, and their bytes used to fill the upper memory (C000h to
 * the BIOS's stubs) and spill below the video memory, out of the game's 640 KB. Translated code
 * reads an overlay's bytes only through that overlay's own code segment: the lifter's `cs:`
 * operands (jump tables, the variables Borland keeps in a code segment), the return addresses a
 * far call pushes (the mod's helper reads the code after them), the frames of the mod's INTs.
 * So each module gets a segment name of its own from a small range (DS_CODE_LO up, one name a
 * module), and a name in that range stands for its bytes in a shadow past the XMS pool, at the
 * linear address the image gave the module, moved up by DS_CODE_SHADOW. Every other segment is
 * plain memory, (segment << 4) + offset, and the room the modules filled is the game's again.
 *
 * The range's own paragraphs (F0100h-F06FFh) are never handed out, so no data pointer, however
 * normalised, is ever named by a segment in it.
 *
 * Included by runtime.h before cpu.h: SEG_OFF is cpu.h's address of a segment and offset (the
 * program's translated games, the runtime's own reads of guest memory); DS_LIN is the same for
 * the modules' inline helpers (module_fast.h), which TinyCC cannot inline as a function.
 */
#ifndef DS_CODE_NAMES_H
#define DS_CODE_NAMES_H
#include <stdint.h>

#define DS_CODE_LO 0xF010u        /* the first module's name */
#define DS_CODE_N  0x60u          /* names in the range (Shattered Lands has 52 modules, the sequel 49) */
#define DS_CODE_SHADOW (0x110000u + 16u * 1024u * 1024u)   /* MEM_SIZE + the XMS pool (xms.h's XMS_KB) */
#define DS_CODE_TOP 0xF000u       /* upper memory the game may use ends here (below the names) */

/* each name's base in the guest's memory array: (name << 4) for a name no module has */
extern uint32_t *ds_code_base;

#define DS_LIN(s, o) ((((uint32_t)(s) - DS_CODE_LO) < DS_CODE_N ? ds_code_base[(uint32_t)(s) - DS_CODE_LO] \
                                                              : (uint32_t)(s) << 4) + (uint32_t)(o))
#define SEG_OFF(seg, off) DS_LIN((uint16_t)(seg), (uint16_t)(off))

#endif

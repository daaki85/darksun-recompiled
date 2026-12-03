#ifndef DS_CONVERSATION_ART_H
#define DS_CONVERSATION_ART_H
#include <stdint.h>
#include "wide_layout.h"
int conversation_art_load(int sequel, int mod);
void conversation_slab(uint32_t *pixels,const uint32_t *palette,PanelRect rect);
int conversation_text(uint32_t *pixels, PanelRect rect,const char *text,uint32_t ink);
#endif

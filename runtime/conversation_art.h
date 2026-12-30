#ifndef DS_CONVERSATION_ART_H
#define DS_CONVERSATION_ART_H
#include <stdint.h>
#include "wide_layout.h"
/* Width of the guest scroll and continue controls in the wide canvas. */
enum { CONVERSATION_ARROW_W = 14, CONVERSATION_UP_H = 10, CONVERSATION_MORE_H = 35 };   /* in the game's dots */
enum { CONVERSATION_CONTROLS_WIDTH = 85, CONVERSATION_BEVEL = 20, CONVERSATION_CORNER = 5 };
int inventory_natural_span(const uint8_t *live,int ink,int y,int *start);
int inventory_dice_row(const uint8_t *live,int ink,int y);
int inventory_sheet_ink(const uint8_t *live);
int inventory_art_load(void);
int inventory_shop_rects(PanelRect *face,PanelRect *sell,PanelRect *more);
int inventory_background_pixel(unsigned offset,uint8_t colour);
void inventory_frame(uint32_t *dst,const uint32_t *palette);
int conversation_art_load(int sequel, int mod);
const uint8_t *look_background(void);
int look_stat_row(const uint8_t *live,int ink,int x,int y,const char *label);
unsigned conversation_stone_pixel(PanelRect rect,int x,int y);
void conversation_slab(uint32_t *pixels,const uint32_t *palette,PanelRect rect,int controls);   /* CONTROLS: the game's arrows stay */
void conversation_heading(uint32_t *pixels,PanelRect rect,const char *text,uint32_t ink,int inventory);
void inventory_ink_texel(uint32_t *dst,int x,int y,int scale,int shadow,uint32_t ink);
void inventory_field_text(uint8_t rows[6][320],int x,const char *text);
int conversation_line_width(const char *text,int scale);
void inventory_damage_line(uint32_t *dst,int x,int y,int width,const char *text,uint32_t ink);
void conversation_line(uint32_t *dst,int x,int y,const char *text,int scale,uint32_t ink);
int look_status_text(uint32_t *pixels,PanelRect rect,const char *text,uint32_t ink,int scale);
int inventory_text_scaled(uint32_t *pixels,PanelRect rect,const char *text,uint32_t ink,int scale);
int conversation_text(uint32_t *pixels, PanelRect rect,const char *text,uint32_t ink);
int conversation_lines(int width,const char *text,int scale,const char **starts,int cap);   /* where each line starts, wrapped at WIDTH */
void conversation_arrow(uint32_t *pixels,const uint32_t *palette,int x,int y,int down,int lit);   /* the talk box's: up, or down under MORE */
int conversation_text_sized(uint32_t *pixels, PanelRect rect,const char *text,uint32_t ink,int scale);
int parchment_text(uint32_t *pixels,PanelRect rect,const char *text,uint32_t ink,int scale);
int parchment_capitals(uint32_t *pixels,int x,int y,const char *text,int scale,int gap,uint32_t ink);
int creation_art_load(int sequel,int mod,uint8_t stone[320*200],uint8_t patch[90*125]);
int creation_icon(int sequel,int mod,unsigned id,uint8_t *pixels,unsigned max,unsigned *w,unsigned *h);
#endif

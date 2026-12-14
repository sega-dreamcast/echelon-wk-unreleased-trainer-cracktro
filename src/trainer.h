/* trainer.h - the Echelon trainer menu effect, independent of the hardware */

#ifndef TRAINER_H
#define TRAINER_H

#include <stdint.h>

#define SCREEN_W 640
#define SCREEN_H 480

/* Textures used by gfx_sprite(). */
enum {
    TEX_MENU_FONT = 0,      /* 256x64, 16x16 glyphs, 16 per row from ASCII 32 */
    TEX_FONT,               /* 256x213 in a 256x256 texture, 32x26 glyphs */
    TEX_COUNT
};

/* Drawing backend: the PVR on the Dreamcast, a software rasteriser on a PC
   (tools/host_render.c). Primitives are drawn in call order, each one blended
   over what is already there (colours are 0xAARRGGBB, not premultiplied). */
void gfx_rect(float x0, float y0, float x1, float y1, uint32_t argb);
/* Triangle strip of n vertices (xy: x0, y0, x1, y1...), one colour per
   vertex. Only used with the same colour on the three vertices of every
   triangle that has an area, so Gouraud and flat shading give the same
   result. One strip is one object for the PVR's tile lists: many separate
   rectangles in the same tile overflow them (polygons then go missing). */
void gfx_strip(int n, const float *xy, const uint32_t *argb);
void gfx_sprite(int tex, float x, float y, float w, float h, float u, float v);

/* Resets the effect to its first frame. */
void trainer_init(void);

/* Menu controls (not in the original, see trainer.c): move the cursor one
   option up (-1) or down (+1), toggle the option under it. */
void trainer_move(int dir);
void trainer_toggle(void);

/* Draws one frame (one call of draw() in the original, which ran at 60 Hz)
   and advances the animation. */
void trainer_frame(void);

#endif

/* gfx_pvr.h - PVR backend of the trainer (see trainer.h for the primitives) */

#ifndef GFX_PVR_H
#define GFX_PVR_H

int gfx_init(void);         /* PVR, palette, textures; < 0 on error */
void gfx_begin(void);       /* waits for the next frame */
void gfx_end(void);
void gfx_shutdown(void);

#endif

/* gfx_pvr.c - drawing backend for the Dreamcast PVR (KallistiOS)
 *
 * Everything goes in the translucent list, in submission order (autosort
 * off, depth test off), which gives the canvas' painter's order. The
 * background colour is the black screen. Textures are
 * 8bpp paletted (exact colours of the PNGs, palette in ARGB8888).
 */

#include <kos.h>
#include "gfx_pvr.h"
#include "trainer.h"
#include "tables.h"

extern const uint8_t tex_menu_font[], tex_font[];

static pvr_ptr_t tex_vram[TEX_COUNT];
static const int tex_w[TEX_COUNT] = { 256, 256 };
static const int tex_h[TEX_COUNT] = { 64, 256 };

static pvr_poly_hdr_t hdr_col, hdr_tex[TEX_COUNT];
static enum { CUR_NONE, CUR_COL, CUR_TEX0 } current;

static void setup_cxt(pvr_poly_cxt_t *cxt) {
    cxt->gen.culling = PVR_CULLING_NONE;
    cxt->depth.comparison = PVR_DEPTHCMP_ALWAYS;
    cxt->depth.write = PVR_DEPTHWRITE_DISABLE;
}

int gfx_init(void) {
    pvr_init_params_t params = {
        /* Translucent list only, 32-word bins. Near the centre up to 48
           tunnel squares, the copper and the text share a tile: without
           overflow blocks the last polygons of a full tile list are lost
           (the text and the scroller vanished on the console). */
        .opb_sizes = { PVR_BINSIZE_0, PVR_BINSIZE_0, PVR_BINSIZE_32,
                       PVR_BINSIZE_0, PVR_BINSIZE_0 },
        .vertex_buf_size = 256 * 1024,
        .dma_enabled = 0,
        .fsaa_enabled = 0,
        .autosort_disabled = 1,     /* polygons drawn in submission order */
        .opb_overflow_count = 4
    };
    const uint8_t *src[TEX_COUNT] = { tex_menu_font, tex_font };
    pvr_poly_cxt_t cxt;
    int i;

    if(pvr_init(&params) < 0)
        return -1;
    pvr_set_bg_color(0.0f, 0.0f, 0.0f);

    pvr_set_pal_format(PVR_PAL_ARGB8888);
    for(i = 0; i < PAL_SIZE; i++)
        pvr_set_pal_entry(i, pal_argb[i]);

    pvr_poly_cxt_col(&cxt, PVR_LIST_TR_POLY);
    setup_cxt(&cxt);
    pvr_poly_compile(&hdr_col, &cxt);

    for(i = 0; i < TEX_COUNT; i++) {
        size_t size = (size_t)tex_w[i] * tex_h[i];

        tex_vram[i] = pvr_mem_malloc(size);
        if(!tex_vram[i])
            return -1;
        pvr_txr_load(src[i], tex_vram[i], size);
        pvr_poly_cxt_txr(&cxt, PVR_LIST_TR_POLY,
                         PVR_TXRFMT_PAL8BPP | PVR_TXRFMT_8BPP_PAL(0) | PVR_TXRFMT_TWIDDLED,
                         tex_w[i], tex_h[i], tex_vram[i], PVR_FILTER_NONE);
        setup_cxt(&cxt);
        pvr_poly_compile(&hdr_tex[i], &cxt);
    }

    return 0;
}

void gfx_shutdown(void) {
    pvr_shutdown();
}

void gfx_begin(void) {
    pvr_wait_ready();
    pvr_scene_begin();
    pvr_list_begin(PVR_LIST_TR_POLY);
    current = CUR_NONE;
}

void gfx_end(void) {
    pvr_list_finish();
    pvr_scene_finish();
}

static void use(int which) {
    if((int)current == which)
        return;
    if(which == CUR_COL)
        pvr_prim(&hdr_col, sizeof(hdr_col));
    else
        pvr_prim(&hdr_tex[which - CUR_TEX0], sizeof(pvr_poly_hdr_t));
    current = which;
}

void gfx_rect(float x0, float y0, float x1, float y1, uint32_t argb) {
    const float xy[8] = { x0, y0, x1, y0, x0, y1, x1, y1 };
    const uint32_t col[4] = { argb, argb, argb, argb };

    gfx_strip(4, xy, col);
}

void gfx_strip(int n, const float *xy, const uint32_t *argb) {
    pvr_vertex_t vert;
    int i;

    use(CUR_COL);
    for(i = 0; i < n; i++) {
        vert.flags = i == n - 1 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX;
        vert.x = xy[i * 2];
        vert.y = xy[i * 2 + 1];
        vert.z = 1.0f;
        vert.u = vert.v = 0.0f;
        vert.argb = argb[i];
        vert.oargb = 0;
        pvr_prim(&vert, sizeof(vert));
    }
}

static void sprite_strip(const float *x, const float *y, const float *u, const float *v) {
    pvr_vertex_t vert;
    int i;

    for(i = 0; i < 4; i++) {
        vert.flags = i == 3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX;
        vert.x = x[i];
        vert.y = y[i];
        vert.z = 1.0f;
        vert.u = u[i];
        vert.v = v[i];
        vert.argb = 0xffffffff;
        vert.oargb = 0;
        pvr_prim(&vert, sizeof(vert));
    }
}

void gfx_sprite(int t, float x, float y, float w, float h, float u, float v) {
    const float xs[4] = { x, x + w, x, x + w };
    const float ys[4] = { y, y, y + h, y + h };
    const float u0 = u / tex_w[t], u1 = (u + w) / tex_w[t];
    const float v0 = v / tex_h[t], v1 = (v + h) / tex_h[t];
    const float us[4] = { u0, u1, u0, u1 };
    const float vs[4] = { v0, v0, v1, v1 };

    use(CUR_TEX0 + t);
    sprite_strip(xs, ys, us, vs);
}

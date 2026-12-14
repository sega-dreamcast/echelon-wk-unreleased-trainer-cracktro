/* host_render.c - runs the trainer effect on a PC and writes chosen frames
 * as PPM pictures, to compare them with the HTML5 original.
 *
 *   cc -O2 -I src -o host_render tools/host_render.c src/trainer.c src/tables.c -lm
 *   ./host_render data out_prefix 1 100 500     (frame numbers, 1 = first frame)
 *
 * Software rasteriser with the same rules as the PVR: a pixel is covered when
 * its centre is inside the primitive, textures are point sampled.
 */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "trainer.h"
#include "tables.h"

static float fb[SCREEN_H][SCREEN_W][3];
static unsigned char tex[TEX_COUNT][256 * 256];
static const int tex_w[TEX_COUNT] = { 256, 256 };
static const int tex_h[TEX_COUNT] = { 64, 256 };

static void blend(int x, int y, uint32_t c) {
    float a = (c >> 24) / 255.0f;
    float r = (c >> 16 & 255), g = (c >> 8 & 255), b = (c & 255);
    float *p = fb[y][x];

    p[0] = p[0] * (1 - a) + r * a;
    p[1] = p[1] * (1 - a) + g * a;
    p[2] = p[2] * (1 - a) + b * a;
}

void gfx_rect(float x0, float y0, float x1, float y1, uint32_t argb) {
    int x, y;

    for(y = 0; y < SCREEN_H; y++) {
        if(y + 0.5f < y0 || y + 0.5f >= y1)
            continue;
        for(x = 0; x < SCREEN_W; x++)
            if(x + 0.5f >= x0 && x + 0.5f < x1)
                blend(x, y, argb);
    }
}

static float edge(const float *a, const float *b, float px, float py) {
    return (b[0] - a[0]) * (py - a[1]) - (b[1] - a[1]) * (px - a[0]);
}

/* Top-left fill rule, so that triangles sharing an edge never cover the same
   pixel twice (which would blend translucent strips twice). */
static int inside(float e, const float *a, const float *b) {
    float dx = b[0] - a[0], dy = b[1] - a[1];

    if(e != 0.0f)
        return e > 0.0f;
    return dy < 0.0f || (dy == 0.0f && dx > 0.0f);
}

static void triangle(const float *a, const float *b, const float *c, uint32_t argb) {
    const float *v[3] = { a, b, c };
    float area = edge(a, b, c[0], c[1]);
    float minx, maxx, miny, maxy;
    int x, y;

    if(area == 0.0f)
        return;
    if(area < 0.0f) {                   /* make it counter-clockwise */
        v[1] = c;
        v[2] = b;
    }
    minx = fminf(a[0], fminf(b[0], c[0]));
    maxx = fmaxf(a[0], fmaxf(b[0], c[0]));
    miny = fminf(a[1], fminf(b[1], c[1]));
    maxy = fmaxf(a[1], fmaxf(b[1], c[1]));
    for(y = (int)floorf(miny); y <= (int)ceilf(maxy); y++) {
        if(y < 0 || y >= SCREEN_H)
            continue;
        for(x = (int)floorf(minx); x <= (int)ceilf(maxx); x++) {
            float px = x + 0.5f, py = y + 0.5f;

            if(x < 0 || x >= SCREEN_W)
                continue;
            if(inside(edge(v[0], v[1], px, py), v[0], v[1])
               && inside(edge(v[1], v[2], px, py), v[1], v[2])
               && inside(edge(v[2], v[0], px, py), v[2], v[0]))
                blend(x, y, argb);
        }
    }
}

void gfx_strip(int n, const float *xy, const uint32_t *argb) {
    int i;

    for(i = 0; i + 2 < n; i++)
        triangle(&xy[i * 2], &xy[i * 2 + 2], &xy[i * 2 + 4], argb[i + 2]);
}

static int twiddle(int x, int y) {
    int t = 0, bit;

    for(bit = 0; bit < 10; bit++) {
        t |= ((y >> bit) & 1) << (2 * bit);
        t |= ((x >> bit) & 1) << (2 * bit + 1);
    }
    return t;
}

void gfx_sprite(int t, float x, float y, float w, float h, float u, float v) {
    int i, j, side = tex_w[t] < tex_h[t] ? tex_w[t] : tex_h[t];

    for(j = 0; j < (int)h; j++)
        for(i = 0; i < (int)w; i++) {
            int sx = (int)x + i, sy = (int)y + j, tx = (int)u + i, ty = (int)v + j, idx;

            if(sx < 0 || sx >= SCREEN_W || sy < 0 || sy >= SCREEN_H)
                continue;
            idx = tex[t][(tx / side + ty / side) * side * side + twiddle(tx % side, ty % side)];
            if(idx)
                blend(sx, sy, pal_argb[idx]);
        }
}

static void load(const char *dir, const char *name, int t) {
    char path[512];
    FILE *f;

    snprintf(path, sizeof(path), "%s/%s", dir, name);
    if(!(f = fopen(path, "rb")) || fread(tex[t], 1, tex_w[t] * tex_h[t], f) != (size_t)(tex_w[t] * tex_h[t])) {
        fprintf(stderr, "cannot read %s\n", path);
        exit(1);
    }
    fclose(f);
}

int main(int argc, char **argv) {
    int frame, last = 0, i;

    if(argc < 4) {
        fprintf(stderr, "usage: %s datadir out_prefix frame...\n", argv[0]);
        return 1;
    }
    load(argv[1], "menu_font.tex", TEX_MENU_FONT);
    load(argv[1], "font.tex", TEX_FONT);
    for(i = 3; i < argc; i++)
        if(atoi(argv[i]) > last)
            last = atoi(argv[i]);

    trainer_init();
    if(getenv("HOST_YEAH")) {           /* test of the menu controls */
        trainer_move(2);
        trainer_toggle();
        trainer_move(3);
        trainer_toggle();
    }
    for(frame = 1; frame <= last; frame++) {
        memset(fb, 0, sizeof(fb));      /* PVR background colour: black */
        trainer_frame();
        for(i = 3; i < argc; i++)
            if(atoi(argv[i]) == frame) {
                char path[512];
                FILE *f;
                int x, y;

                snprintf(path, sizeof(path), "%s%05d.ppm", argv[2], frame);
                f = fopen(path, "wb");
                fprintf(f, "P6\n%d %d\n255\n", SCREEN_W, SCREEN_H);
                for(y = 0; y < SCREEN_H; y++)
                    for(x = 0; x < SCREEN_W; x++) {
                        unsigned char c[3];
                        int k;
                        for(k = 0; k < 3; k++)
                            c[k] = (unsigned char)(fb[y][x][k] + 0.5f);
                        fwrite(c, 1, 3, f);
                    }
                fclose(f);
            }
    }
    return 0;
}

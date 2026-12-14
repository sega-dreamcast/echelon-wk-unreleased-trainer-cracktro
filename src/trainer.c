/* trainer.c - the Echelon trainer menu (Wayne Kerr, unreleased, January 2001)
 *
 * Transcription of draw() in scrollerold.js (the Flashtro HTML5 version),
 * one call of trainer_frame() per call of draw(). The canvas layers of the
 * original become primitives drawn in the same order:
 *
 *   1. black screen
 *   2. copper bar behind the menu (buf4 + buf5, drawn at 70 % over black)
 *   3. tunnel of 48 green wireframe squares (buf6)
 *   4. menu text (a picture at (78,100) in the original, drawn here with
 *      the 16x16 font cut from it, assets/menu_font.png)
 *   5. two white lines, the bottom copper bar and its shading
 *   6. the scroller (buf7) at y = 430
 *
 * Added for the Dreamcast (the HTML5 version has no controls, and Wayne Kerr
 * called the menu unfinished): the menu copper bar is a cursor that up and
 * down move over the eight options, and A toggles an option between NOPE and
 * YEAH.
 *
 * Quirks of the original kept on purpose:
 *   - the tunnel is centred on y = 256 (cy = 512 >> 1), not 240;
 *   - buf7 starts filled with black over 680 pixels, which scrolls away with
 *     the text and uncovers the bottom copper bar from the right;
 *   - globalAlpha values above 1 are ignored by the canvas, so the menu
 *     copper columns where 0.01 + sin(i / 30) > 1 are fully opaque;
 *   - "source-darken" is not a canvas operation: the menu copper columns are
 *     plain source-over.
 */

#include <math.h>
#include "trainer.h"
#include "tables.h"

/* Tunnel line look: the canvas strokes each square three times with a 1 px
   antialiased line. Without antialiasing, a 1.5 px wide band at 94 % gives
   the closest picture to Chrome's (measured on frames 1, 100 and 300 with
   tools/host_render.c; the geometry itself matches pixel for pixel). */
#define LINE_RGB    0x185f18
#ifndef LINE_WIDTH
#define LINE_WIDTH  1.5f
#endif
#ifndef LINE_ALPHA
#define LINE_ALPHA  0xf0
#endif

#define COLLISTLENGTH (128 * 3)

#define SCROLL_W      720       /* buf7 width */
#define SCROLL_Y      430
#define SCROLL_SPEED  4
#define GLYPH_W       32
#define GLYPH_H       26
#define MAX_GLYPHS    32

typedef struct {
    int shift;      /* value of `shifts` when the glyph was drawn at x = 640 */
    int fx, fy;     /* glyph position in the font (fx in glyphs, fy in pixels) */
} glyph_t;

/* Menu text: 16x16 glyphs on rows 20 px apart. */
#define MENU_X        100       /* first column of the options */
#define TITLE_Y       114
#define OPTION_Y      174       /* first option */
#define OPTION_STEP   20
#define OPTIONS       8
#define ANSWER_X      (MENU_X + 24 * GLYPH_S)   /* NOPE / YEAH column */
#define GLYPH_S       16
#define GLYPHS_ROW    16        /* glyphs per row in the font, from ASCII 32 */

static int cursor;
static int yeah[OPTIONS];

static int colcount, colcount2;
static int vv, b1;
static int sc_cx, sc_pos;
static int shifts;                  /* 1 px scroll steps since the start */
static glyph_t glyphs[MAX_GLYPHS];
static int glyph_head, glyph_count;

static uint32_t argb(int a, int r, int g, int b) {
    return ((uint32_t)a << 24) | ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
}

static int clamp255(float v) {
    int i = (int)(v + 0.5f);
    return i < 0 ? 0 : (i > 255 ? 255 : i);
}

/* Colour of entry `idx` (a multiple of 3) of scrollcoltable, mixed:
   result = scale * (base * (1 - a) + over * a). */
static uint32_t mix(int base, int over, float a, float scale, int alpha) {
    const unsigned char *p = &coltable[base];
    const unsigned char *q = &coltable[over];

    return argb(alpha,
                clamp255(scale * (p[0] * (1.0f - a) + q[0] * a)),
                clamp255(scale * (p[1] * (1.0f - a) + q[1] * a)),
                clamp255(scale * (p[2] * (1.0f - a) + q[2] * a)));
}

void trainer_init(void) {
    colcount = COLLISTLENGTH;
    colcount2 = COLLISTLENGTH / 2;
    vv = b1 = 0;
    sc_cx = sc_pos = 0;
    cursor = 0;
    for(int i = 0; i < OPTIONS; i++)
        yeah[i] = 0;
    shifts = 0;
    glyph_head = glyph_count = 0;
}

/* --- scroller ------------------------------------------------------------ */

static void scroller_step(void) {
    int k;

    for(k = 0; k < SCROLL_SPEED; k++) {
        if(sc_cx >= GLYPH_W) {
            int chr, fx, fy = 0, j;
            glyph_t *g;

            sc_cx = 0;
            chr = (unsigned char)scroll_text[sc_pos++] - 32;
            fx = chr;
            for(j = 0; j < 8; j++) {
                if(fx > 7) {
                    fx -= 8;
                    fy += GLYPH_H;
                }
            }
            if(scroll_text[sc_pos] == '\0')
                sc_pos = 0;

            /* Drop the oldest glyph if it is off screen (or the ring is full). */
            if(glyph_count == MAX_GLYPHS) {
                glyph_head = (glyph_head + 1) % MAX_GLYPHS;
                glyph_count--;
            }
            g = &glyphs[(glyph_head + glyph_count) % MAX_GLYPHS];
            g->shift = shifts;
            g->fx = fx;
            g->fy = fy;
            glyph_count++;
        }
        sc_cx++;
        shifts++;
    }

    while(glyph_count && SCREEN_W - (shifts - glyphs[glyph_head].shift) <= -GLYPH_W) {
        glyph_head = (glyph_head + 1) % MAX_GLYPHS;
        glyph_count--;
    }
}

static void scroller_draw(void) {
    int i, black_end = 680 - shifts;

    if(black_end > 0)
        gfx_rect(0, SCROLL_Y, black_end < SCREEN_W ? black_end : SCREEN_W,
                 SCROLL_Y + GLYPH_H, 0xff000000);

    for(i = 0; i < glyph_count; i++) {
        const glyph_t *g = &glyphs[(glyph_head + i) % MAX_GLYPHS];
        int x = SCREEN_W - (shifts - g->shift);
        int w = GLYPH_W, u = g->fx * GLYPH_W;

        if(x >= SCREEN_W)
            continue;
        if(x + w > SCREEN_W)
            w = SCREEN_W - x;
        gfx_sprite(TEX_FONT, (float)x, SCROLL_Y, (float)w, GLYPH_H,
                   (float)u, (float)g->fy);
    }
}

/* --- coppers -------------------------------------------------------------- */

/* buf4 (colour A over 464x20) with buf5 (84 columns of 5 px, colour B,
   alpha 0.01 + sin(i / 30)) drawn at globalAlpha 0.7 at (89,152): rows 20 to
   39 of buf4 land on y 172 to 191, over the black screen. */
static void menu_copper_draw(void) {
    const float y0 = 172.0f + cursor * OPTION_STEP, y1 = y0 + 20;
    float xy[85 * 8];
    uint32_t col[85 * 4];
    int i, n = 0;

    /* One strip: every column is a quad of 4 vertices of its colour, the
       triangles joining two columns are degenerate (zero area). */
    for(i = 0; i <= 84; i++) {
        float x0 = 89.0f + i * 5, x1 = i < 84 ? x0 + 5 : 89.0f + 464;
        float a = 0.01f + sinf(i / 30.0f);
        uint32_t c;
        int k;

        if(a > 1.0f)        /* invalid globalAlpha: the previous value (1) stays */
            a = 1.0f;
        c = i < 84 ? mix(colcount, colcount2, a, 0.7f, 0xff)
                   : mix(colcount, colcount, 0, 0.7f, 0xff);
        xy[n * 2 + 0] = x0; xy[n * 2 + 1] = y0;
        xy[n * 2 + 2] = x0; xy[n * 2 + 3] = y1;
        xy[n * 2 + 4] = x1; xy[n * 2 + 5] = y0;
        xy[n * 2 + 6] = x1; xy[n * 2 + 7] = y1;
        for(k = 0; k < 4; k++)
            col[n + k] = c;
        n += 4;
    }
    gfx_strip(n, xy, col);
}

/* Colour A over y 432-451, then 23 rows of colour B at alpha
   0.1 + sin(i / 16) / 2.6 from y 432 (the last three over the black gap). */
static void bottom_copper_draw(void) {
    float xy[23 * 8];
    uint32_t col[23 * 4];
    int i, k, n = 0;

    /* One strip of 23 one-pixel rows (see menu_copper_draw). */
    for(i = 0; i < 23; i++) {
        float a = 0.1f + sinf(i / 16.0f) / 2.6f;
        float y = 432.0f + i;
        uint32_t c = i < 20 ? mix(colcount, colcount2, a, 1.0f, 0xff)
                            : mix(colcount2, colcount2, 0, 1.0f, clamp255(a * 255));

        xy[n * 2 + 0] = 0;        xy[n * 2 + 1] = y;
        xy[n * 2 + 2] = SCREEN_W; xy[n * 2 + 3] = y;
        xy[n * 2 + 4] = 0;        xy[n * 2 + 5] = y + 1;
        xy[n * 2 + 6] = SCREEN_W; xy[n * 2 + 7] = y + 1;
        for(k = 0; k < 4; k++)
            col[n + k] = c;
        n += 4;
    }
    gfx_strip(n, xy, col);
}

/* --- tunnel --------------------------------------------------------------- */

/* One square outline as a ring strip (outer and inner corners alternating,
   mitred corners like the canvas' default line join). */
static void ring(const float *px, const float *py) {
    float cx = (px[0] + px[1] + px[2] + px[3]) * 0.25f;
    float cy = (py[0] + py[1] + py[2] + py[3]) * 0.25f;
    float xy[20];
    uint32_t col[10];
    int k;

    for(k = 0; k < 5; k++) {
        int c = k & 3;
        float dx = px[c] - cx, dy = py[c] - cy;
        float len = sqrtf(dx * dx + dy * dy);
        /* corner of a square: the mitre is sqrt(2) * half the width away */
        float m = len > 0.001f ? LINE_WIDTH * 0.70710678f / len : 0.0f;

        xy[k * 4 + 0] = px[c] + dx * m; xy[k * 4 + 1] = py[c] + dy * m;
        xy[k * 4 + 2] = px[c] - dx * m; xy[k * 4 + 3] = py[c] - dy * m;
        col[k * 2] = col[k * 2 + 1] = ((uint32_t)LINE_ALPHA << 24) | LINE_RGB;
    }
    gfx_strip(10, xy, col);
}

/* make3d(newz, d) of the original for the square DATA = (+-260, +-260, 0).
   xr = yr = 0 and z = 0, so only the rotation around Z is left, and the
   perspective factor 256 / (256 + z) is 1. */
static void tunnel_draw(void) {
    static const float data[4][2] = {
        { 260, 260 }, { -260, 260 }, { -260, -260 }, { 260, -260 }
    };
    const int zl = SINZ_LEN / 2, xl = SINX_LEN / 2;
    int i, k;

    for(i = 0; i < 48; i++) {
        int val1 = vv + i, val2 = b1 + i;
        float zr, cz, zc, zs, px[4], py[4];

        if(val1 >= zl)
            val1 -= zl;
        if(val2 >= xl)
            val2 -= xl;
        zr = sinx[val1] * i / 100.0f;
        cz = 156.0f + i * 48 + sinz[val2] * i * 6;
        zc = cosf(zr);
        zs = sinf(zr);

        for(k = 0; k < 4; k++) {
            float x = data[k][0], y = data[k][1];
            float xa = x * zc - y * zs;
            float ya = y * zc + x * zs;
            /* (x * z) << 8 truncates to an integer; then z += cz with z = 1 */
            int xi = (int)xa * 256, yi = (int)ya * 256;

            px[k] = floorf(xi / (1.0f + cz) + 320.0f);
            py[k] = floorf(yi / (1.0f + cz) + 256.0f);
        }
        ring(px, py);
    }
}

/* --- menu text and controls ------------------------------------------------ */

void trainer_move(int dir) {
    cursor = (cursor + dir + OPTIONS) % OPTIONS;
}

void trainer_toggle(void) {
    yeah[cursor] = !yeah[cursor];
}

/* The font has ASCII 32 to 95 (no lower case). The characters that are not in
   the original picture were added for the Dreamcast (listed
   in README.md). */
static void menu_print(int x, int y, const char *s) {
    for(; *s; s++, x += GLYPH_S) {
        int chr = (unsigned char)*s - 32;

        if(chr > 0 && chr < 64)
            gfx_sprite(TEX_MENU_FONT, (float)x, (float)y, GLYPH_S, GLYPH_S,
                       (float)(chr % GLYPHS_ROW * GLYPH_S), (float)(chr / GLYPHS_ROW * GLYPH_S));
    }
}

static void menu_text_draw(void) {
    char option[] = "INFINITE OPTION 1";
    int i;

    menu_print(MENU_X + 2 * GLYPH_S, TITLE_Y, "ECHELON PROUDLY PRESENTS");
    menu_print(MENU_X + 3 * GLYPH_S, TITLE_Y + OPTION_STEP, "LESBIAN BIKER MICE  +8");

    for(i = 0; i < OPTIONS; i++) {
        int y = OPTION_Y + i * OPTION_STEP;

        option[sizeof(option) - 2] = (char)('1' + i);
        menu_print(MENU_X, y, option);
        menu_print(ANSWER_X, y, yeah[i] ? "YEAH" : "NOPE");
    }
}

/* --- frame ---------------------------------------------------------------- */

void trainer_frame(void) {
    scroller_step();

    colcount -= 3;
    if(colcount == 0)
        colcount = COLLISTLENGTH;
    colcount2 += 3;
    if(colcount2 == COLLISTLENGTH)
        colcount2 = 0;

    /* black screen: the PVR background colour */
    menu_copper_draw();
    tunnel_draw();

    if(++b1 >= SINX_LEN / 2)
        b1 = 0;
    if(++vv >= SINZ_LEN / 2)
        vv = 0;

    menu_text_draw();

    gfx_rect(0, 426, SCREEN_W, 428, 0xffffffff);
    gfx_rect(0, 426 + 32, SCREEN_W, 428 + 32, 0xffffffff);
    bottom_copper_draw();
    scroller_draw();
}

/*
 * render.c - PICKLE FOREST: NEW LEAF DS top-screen renderer
 *
 *  - a software "rolling-log" curved-horizon 3D village / main street /
 *    420 island (adapted from PICKLE FOREST DS), with seasonal tile textures,
 *    pre-rendered pixel sprites, shadows, night glows and weather;
 *  - procedural cutscene backdrops (train, town hall, plaza, museum, rail
 *    crossing, cafe, bridge, camp, moonlit sea, island, relic gallery, bell
 *    tower, 420 lighthouse, festival fireworks).
 */
#include <string.h>
#include "game.h"
#include "font_kr.h"
#include "font.h"

#define COL_BORDER  RGB8(96, 160, 214)
#define COL_TEXT    RGB8(240, 246, 255)
#define COL_DIM     RGB8(152, 172, 204)
#define COL_GOLD    RGB8(255, 214, 90)
#define COL_GREEN   RGB8(120, 230, 150)
#define COL_PINK    RGB8(255, 140, 180)
#define COL_RED     RGB8(240, 96, 96)
#define COL_WHITE   RGB8(255, 255, 255)

/* ====================================================================== */
/*  tiny sprite canvas library                                             */
/* ====================================================================== */
#define SPR_POOL_MAX 110000
static uint16_t spr_pool[SPR_POOL_MAX];
static int spr_used;

typedef struct { int w, h; uint16_t *px; int solid_y0; } Sprite;

static Sprite spr_make(int w, int h)
{
    Sprite s;
    if (spr_used + w * h > SPR_POOL_MAX) { s.w = 0; s.h = 0; s.px = 0; s.solid_y0 = 0; return s; }
    s.w = w; s.h = h; s.px = spr_pool + spr_used; spr_used += w * h; s.solid_y0 = 0;
    memset(s.px, 0, sizeof(uint16_t) * (size_t)(w * h));
    return s;
}
static void cv_pix(const Sprite *s, int x, int y, uint16_t c)
{
    if ((unsigned)x < (unsigned)s->w && (unsigned)y < (unsigned)s->h) s->px[y * s->w + x] = c;
}
static void cv_fill_rect(const Sprite *s, int x, int y, int w, int h, uint16_t c)
{
    int x0 = x < 0 ? 0 : x, x1 = x + w - 1, y0 = y < 0 ? 0 : y, y1 = y + h - 1, yy, xx;
    if (x1 >= s->w) x1 = s->w - 1;
    if (y1 >= s->h) y1 = s->h - 1;
    for (yy = y0; yy <= y1; yy++)
        for (xx = x0; xx <= x1; xx++) s->px[yy * s->w + xx] = c;
}
static void cv_rect(const Sprite *s, int x, int y, int w, int h, uint16_t c)
{
    cv_fill_rect(s, x, y, w, 1, c); cv_fill_rect(s, x, y + h - 1, w, 1, c);
    cv_fill_rect(s, x, y, 1, h, c); cv_fill_rect(s, x + w - 1, y, 1, h, c);
}
static int cv_isqrt(int v)
{
    int r = 0;
    if (v <= 0) return 0;
    while ((r + 1) * (r + 1) <= v) r++;
    return r;
}
static void cv_fill_ellipse(const Sprite *s, int cx, int cy, int rx, int ry, uint16_t c)
{
    int dy;
    if (rx <= 0 || ry <= 0) return;
    for (dy = -ry; dy <= ry; dy++) {
        int t = ry * ry - dy * dy, hw;
        if (t < 0) t = 0;
        hw = cv_isqrt(rx * rx * t) / ry;
        cv_fill_rect(s, cx - hw, cy + dy, hw * 2 + 1, 1, c);
    }
}
static void cv_fill_circle(const Sprite *s, int cx, int cy, int r, uint16_t c) { cv_fill_ellipse(s, cx, cy, r, r, c); }
static void cv_round_rect(const Sprite *s, int x, int y, int w, int h, int r, uint16_t col)
{
    int dy;
    if (w <= 0 || h <= 0) return;
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    for (dy = 0; dy < h; dy++) {
        int inset = 0;
        if (r > 0) {
            int d = (dy < r) ? (r - 1 - dy) : (dy >= h - r ? dy - (h - r) : r);
            if (d < r) {
                int e = r - d, i;
                inset = r;
                for (i = 0; i <= r; i++) if (i * i + e * e <= r * r) { inset = r - i; break; }
            }
        }
        cv_fill_rect(s, x + inset, y + dy, w - 2 * inset, 1, col);
    }
}
static void cv_jamo(const Sprite *s, int x, int y, int jamo, int scale, uint16_t col, uint16_t outline)
{
    int rx, ry, ox, oy;
    const uint16_t *rows;
    if (jamo < 0 || jamo >= KR_JAMO_COUNT) return;
    rows = kr_jamo_single[jamo];
    if (outline) {
        for (oy = -1; oy <= 1; oy++) for (ox = -1; ox <= 1; ox++) {
            if (!ox && !oy) continue;
            for (ry = 0; ry < 10; ry++) {
                uint16_t bits = rows[ry];
                for (rx = 0; rx < 10; rx++) if (bits & (1u << rx)) cv_fill_rect(s, x + rx * scale + ox, y + ry * scale + oy, scale, scale, outline);
            }
        }
    }
    for (ry = 0; ry < 10; ry++) {
        uint16_t bits = rows[ry];
        for (rx = 0; rx < 10; rx++) if (bits & (1u << rx)) cv_fill_rect(s, x + rx * scale, y + ry * scale, scale, scale, col);
    }
}
static void cv_roof(Sprite *s, int cx, int ytop, int ybot, int wtop, int wbot, uint16_t col, uint16_t shade)
{
    int y;
    for (y = ytop; y <= ybot; y++) {
        int t = (y - ytop) * 256 / (ybot - ytop + 1);
        int w = wtop + (((wbot - wtop) * t) >> 8);
        int x0 = cx - w / 2;
        cv_fill_rect(s, x0, y, w, 1, ((y - ytop) % 5 == 1) ? shade : col);
        cv_pix(s, x0, y, shade); cv_pix(s, x0 + w - 1, y, shade);
    }
    /* 3D roof: sunlit ridge highlight, shaded side slopes and an eave shadow */
    { int hw = wtop - 4; if (hw > 2) cv_fill_rect(s, cx - hw / 2, ytop, hw, 1, gfx_mix(col, RGB8(255, 255, 255), 6)); }
    cv_fill_rect(s, cx - wbot / 2 + 1, ytop, 1, ybot - ytop + 1, shade);
    cv_fill_rect(s, cx + wbot / 2 - 2, ytop, 1, ybot - ytop + 1, shade);
    cv_fill_rect(s, cx - wbot / 2 + 2, ybot + 1, wbot - 4, 2, gfx_shade(shade, 7, 10));
    /* 3D side-wall extrusion only starts below the roof eave */
    s->solid_y0 = ybot + 1;
}
static void mirror_sprite(const Sprite *src, Sprite *dst)
{
    int x, y;
    for (y = 0; y < src->h && y < dst->h; y++)
        for (x = 0; x < src->w && x < dst->w; x++)
            dst->px[y * dst->w + (dst->w - 1 - x)] = src->px[y * src->w + x];
}
static uint32_t h32(uint32_t x)
{
    x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16;
    return x;
}
static uint16_t cons_col(int c) { c = nl_clamp(c, 0, CONS_TOTAL - 1); return RGB8(cons_rgb[c][0], cons_rgb[c][1], cons_rgb[c][2]); }

/* ====================================================================== */
/*  sprites                                                                */
/* ====================================================================== */
static int spr_ready = 0;
static Sprite s_pickle[CONS_TOTAL][4];        /* expr 0..3 */
static Sprite s_player[PC_COUNT][4][2];       /* colour, dir, frame */
static Sprite s_townhall, s_phouse[4], s_npchouse[4];
static Sprite s_mart[3], s_museum, s_cafe, s_clothes, s_post;
static Sprite s_booth[3], s_stand;
static Sprite s_pwp[PWP_COUNT];
static Sprite s_tree[4], s_palm, s_fruittree[5];
static Sprite s_flower[4], s_sprout, s_weed, s_dig, s_sign, s_bug[3];

static void build_pickle(Sprite *s, int c, int expr)
{
    uint16_t body = cons_col(c);
    uint16_t dark = gfx_shade(body, 5, 12);
    uint16_t white = RGB8(255, 255, 255), line = RGB8(36, 30, 44), blush = RGB8(255, 150, 170);
    int ex[2] = { 5, 13 }, i;
    cv_fill_rect(s, 6, 21, 4, 2, dark);
    cv_fill_rect(s, 12, 21, 4, 2, dark);
    cv_jamo(s, 1, 0, c, 2, body, dark);
    for (i = 0; i < 2; i++) {
        cv_fill_rect(s, ex[i], 4, 5, 5, line);
        cv_fill_rect(s, ex[i] + 1, 5, 3, 3, white);
        if (expr == 1) cv_fill_rect(s, ex[i] + 1, 4, 3, 2, line);           /* happy: ^ ^ */
        else cv_fill_rect(s, ex[i] + 2, 6, 1, 2, line);
        if (expr == 2) { cv_fill_rect(s, ex[i], 4, 5, 5, white); cv_fill_rect(s, ex[i] + 2, 6, 1, 1, line); }
    }
    cv_fill_rect(s, 2, 11, 2, 1, blush);
    cv_fill_rect(s, 18, 11, 2, 1, blush);
    if (expr == 1) { cv_fill_rect(s, 8, 13, 6, 1, line); cv_pix(s, 7, 12, line); cv_pix(s, 14, 12, line); }
    else if (expr == 2) { cv_fill_rect(s, 9, 12, 4, 4, line); cv_fill_rect(s, 10, 13, 2, 2, RGB8(200, 90, 90)); }
    else if (expr == 3) { cv_fill_rect(s, 9, 14, 4, 1, line); cv_pix(s, 8, 13, line); cv_pix(s, 13, 13, line); }
    else cv_fill_rect(s, 10, 13, 2, 1, line);
}

static void build_player(Sprite *s, int ci, int dir, int frame, int hat, int shirt, int glasses)
{
    uint16_t hc = RGB8(player_color_rgb_tbl[ci][0], player_color_rgb_tbl[ci][1], player_color_rgb_tbl[ci][2]);
    uint16_t hatc = hat ? RGB8(hat_rgb[hat][0], hat_rgb[hat][1], hat_rgb[hat][2]) : hc;
    uint16_t hat_d = gfx_shade(hatc, 11, 16);
    uint16_t shc = shirt ? RGB8(shirt_rgb[shirt][0], shirt_rgb[shirt][1], shirt_rgb[shirt][2]) : gfx_mix(hc, RGB8(255, 255, 255), 5);
    uint16_t glc = glasses ? RGB8(glasses_rgb[glasses][0], glasses_rgb[glasses][1], glasses_rgb[glasses][2]) : 0;
    uint16_t skin = RGB8(255, 222, 184), shoe = RGB8(72, 52, 46), line = RGB8(54, 42, 54), pants = RGB8(72, 92, 144);
    if (dir == 0) {
        cv_fill_ellipse(s, 10, 5, 7, 4, hatc);
        cv_fill_rect(s, 2, 7, 16, 2, hat_d);
        cv_fill_rect(s, 1, 8, 18, 1, hatc);
        cv_round_rect(s, 4, 9, 12, 8, 3, skin);
        cv_fill_rect(s, 6, 11, 2, 2, line); cv_fill_rect(s, 12, 11, 2, 2, line);
        if (glasses) { cv_fill_rect(s, 5, 10, 4, 4, glc); cv_fill_rect(s, 11, 10, 4, 4, glc); cv_fill_rect(s, 6, 11, 2, 2, RGB8(240, 250, 255)); cv_fill_rect(s, 12, 11, 2, 2, RGB8(240, 250, 255)); }
        cv_fill_rect(s, 8, 14, 4, 1, line);
        cv_round_rect(s, 4, 16, 12, 6, 2, shc);
        cv_fill_rect(s, 2, 17, 2, 4, skin); cv_fill_rect(s, 16, 17, 2, 4, skin);
    } else if (dir == 1) {
        cv_fill_ellipse(s, 10, 5, 7, 4, hatc);
        cv_fill_rect(s, 2, 7, 16, 2, hat_d);
        cv_fill_rect(s, 1, 8, 18, 1, hatc);
        cv_round_rect(s, 4, 9, 12, 7, 3, RGB8(126, 88, 62));
        cv_fill_rect(s, 4, 15, 12, 2, skin);
        cv_round_rect(s, 4, 16, 12, 6, 2, shc);
        cv_fill_rect(s, 2, 17, 2, 4, skin); cv_fill_rect(s, 16, 17, 2, 4, skin);
    } else {
        cv_fill_ellipse(s, 9, 5, 7, 4, hatc);
        cv_fill_rect(s, 1, 7, 16, 2, hat_d);
        cv_fill_rect(s, 0, 8, 17, 1, hatc);
        cv_round_rect(s, 3, 9, 10, 8, 3, skin);
        cv_fill_rect(s, 11, 9, 3, 6, RGB8(126, 88, 62));
        cv_fill_rect(s, 5, 11, 2, 2, line);
        if (glasses) { cv_fill_rect(s, 4, 10, 4, 4, glc); cv_fill_rect(s, 5, 11, 2, 2, RGB8(240, 250, 255)); }
        cv_fill_rect(s, 3, 14, 2, 1, line);
        cv_round_rect(s, 4, 16, 11, 6, 2, shc);
    }
    if (frame == 0) {
        cv_fill_rect(s, 5, 21, 4, 3, pants); cv_fill_rect(s, 5, 24, 4, 1, shoe);
        cv_fill_rect(s, 11, 21, 4, 2, pants); cv_fill_rect(s, 11, 23, 4, 1, shoe);
    } else {
        cv_fill_rect(s, 5, 21, 4, 2, pants); cv_fill_rect(s, 5, 23, 4, 1, shoe);
        cv_fill_rect(s, 11, 21, 4, 3, pants); cv_fill_rect(s, 11, 24, 4, 1, shoe);
    }
}

static void cv_doorstep(Sprite *s, int x, int y, int w, uint16_t mat)
{
    cv_fill_rect(s, x - 2, y, w + 4, 2, RGB8(150, 142, 132));
    cv_fill_rect(s, x, y - 1, w, 2, mat);
    cv_fill_rect(s, x + 1, y - 1, w - 2, 1, gfx_mix(mat, RGB8(255, 255, 255), 4));
}

static void build_townhall(Sprite *s)
{
    uint16_t wall = RGB8(236, 226, 206), line = RGB8(140, 120, 100), roof = RGB8(84, 126, 180), roof_d = RGB8(54, 88, 136);
    cv_round_rect(s, 4, 20, 44, 22, 2, wall);
    cv_rect(s, 4, 20, 44, 22, line);
    cv_roof(s, 26, 4, 21, 20, 50, roof, roof_d);
    cv_fill_rect(s, 24, 1, 4, 10, RGB8(200, 170, 90));
    cv_fill_rect(s, 27, 2, 8, 5, RGB8(255, 214, 90));
    cv_fill_rect(s, 8, 26, 5, 14, RGB8(250, 246, 236)); cv_rect(s, 8, 26, 5, 14, line);
    cv_fill_rect(s, 39, 26, 5, 14, RGB8(250, 246, 236)); cv_rect(s, 39, 26, 5, 14, line);
    cv_round_rect(s, 20, 27, 12, 15, 2, RGB8(150, 96, 58));
    cv_fill_rect(s, 29, 34, 2, 2, COL_GOLD);
    cv_fill_circle(s, 26, 14, 4, RGB8(255, 246, 214));
    cv_fill_rect(s, 26, 12, 1, 3, line); cv_fill_rect(s, 26, 14, 3, 1, line);
    cv_fill_rect(s, 6, 42, 40, 2, RGB8(204, 194, 178));
    cv_doorstep(s, 20, 41, 12, RGB8(196, 80, 70));
}

static void build_player_house(Sprite *s, int level)
{
    if (level == 0) {
        /* tent */
        uint16_t t = RGB8(250, 170, 70), td = RGB8(206, 122, 44);
        cv_roof(s, 24, 6, 38, 4, 46, t, td);
        cv_fill_rect(s, 18, 26, 12, 12, RGB8(90, 60, 40));
        cv_fill_rect(s, 20, 30, 8, 8, RGB8(40, 30, 30));
        cv_fill_rect(s, 22, 2, 2, 6, RGB8(120, 90, 60));
        cv_fill_rect(s, 20, 1, 8, 3, RGB8(240, 90, 90));
        cv_fill_rect(s, 4, 38, 40, 2, RGB8(200, 180, 140));
        cv_doorstep(s, 18, 38, 12, RGB8(150, 110, 80));
    } else if (level == 1) {
        uint16_t wall = RGB8(246, 232, 204), line = RGB8(150, 120, 90), roof = RGB8(226, 160, 70), roof_d = RGB8(186, 120, 48);
        cv_round_rect(s, 7, 22, 34, 20, 2, wall); cv_rect(s, 7, 22, 34, 20, line);
        cv_roof(s, 24, 6, 23, 16, 42, roof, roof_d);
        cv_round_rect(s, 19, 28, 10, 14, 2, RGB8(150, 96, 58));
        cv_fill_rect(s, 26, 35, 2, 2, COL_GOLD);
        cv_fill_rect(s, 10, 27, 6, 6, RGB8(110, 84, 66)); cv_fill_rect(s, 11, 28, 4, 4, RGB8(150, 214, 244));
        cv_fill_rect(s, 32, 27, 6, 6, RGB8(110, 84, 66)); cv_fill_rect(s, 33, 28, 4, 4, RGB8(150, 214, 244));
        cv_fill_rect(s, 8, 42, 32, 2, RGB8(204, 194, 178));
        cv_doorstep(s, 18, 41, 12, RGB8(196, 140, 80));
        cv_fill_rect(s, 27, 1, 6, 2, RGB8(120, 74, 62));
    } else if (level == 2) {
        uint16_t wall = RGB8(246, 232, 204), line = RGB8(150, 120, 90), roof = RGB8(226, 96, 86), roof_d = RGB8(186, 66, 60);
        cv_fill_rect(s, 34, 2, 6, 12, RGB8(176, 112, 92));
        cv_round_rect(s, 4, 22, 40, 20, 2, wall); cv_rect(s, 4, 22, 40, 20, line);
        cv_roof(s, 24, 5, 23, 14, 52, roof, roof_d);
        cv_round_rect(s, 19, 28, 10, 14, 2, RGB8(150, 96, 58));
        cv_fill_rect(s, 26, 35, 2, 2, COL_GOLD);
        cv_fill_rect(s, 8, 27, 7, 7, RGB8(110, 84, 66)); cv_fill_rect(s, 9, 28, 5, 5, RGB8(150, 214, 244));
        cv_fill_rect(s, 33, 27, 7, 7, RGB8(110, 84, 66)); cv_fill_rect(s, 34, 28, 5, 5, RGB8(150, 214, 244));
        cv_fill_rect(s, 8, 36, 7, 2, RGB8(120, 190, 110));
        cv_fill_rect(s, 6, 42, 36, 2, RGB8(204, 194, 178));
        cv_doorstep(s, 18, 41, 12, RGB8(196, 80, 70));
        cv_fill_rect(s, 37, 0, 6, 2, RGB8(110, 66, 52));
    } else {
        /* 2층 저택 */
        uint16_t wall = RGB8(250, 240, 220), line = RGB8(150, 120, 90), roof = RGB8(232, 186, 70), roof_d = RGB8(190, 140, 44);
        uint16_t wall2 = RGB8(236, 220, 196);
        cv_round_rect(s, 4, 22, 48, 22, 2, wall); cv_rect(s, 4, 22, 48, 22, line);
        cv_round_rect(s, 10, 10, 36, 14, 2, wall2); cv_rect(s, 10, 10, 36, 14, line);
        cv_roof(s, 28, 1, 11, 18, 48, roof, roof_d);
        cv_roof(s, 28, 19, 23, 40, 56, roof_d, roof);
        cv_fill_rect(s, 13, 13, 8, 7, RGB8(110, 84, 66)); cv_fill_rect(s, 14, 14, 6, 5, RGB8(170, 226, 250));
        cv_fill_rect(s, 35, 13, 8, 7, RGB8(110, 84, 66)); cv_fill_rect(s, 36, 14, 6, 5, RGB8(170, 226, 250));
        cv_round_rect(s, 23, 28, 11, 16, 2, RGB8(150, 96, 58));
        cv_fill_rect(s, 31, 36, 2, 2, COL_GOLD);
        cv_fill_rect(s, 8, 28, 8, 8, RGB8(110, 84, 66)); cv_fill_rect(s, 9, 29, 6, 6, RGB8(170, 226, 250));
        cv_fill_rect(s, 41, 28, 8, 8, RGB8(110, 84, 66)); cv_fill_rect(s, 42, 29, 6, 6, RGB8(170, 226, 250));
        cv_fill_rect(s, 6, 44, 44, 2, RGB8(210, 200, 184));
        cv_doorstep(s, 22, 43, 13, RGB8(232, 190, 80));
        cv_fill_rect(s, 1, 38, 5, 8, RGB8(120, 200, 110)); cv_fill_rect(s, 50, 38, 5, 8, RGB8(120, 200, 110));
        cv_fill_circle(s, 3, 37, 2, RGB8(255, 150, 180)); cv_fill_circle(s, 52, 37, 2, RGB8(255, 214, 90));
        cv_fill_rect(s, 28, 5, 1, 6, COL_GOLD); cv_pix(s, 31, 6, COL_GOLD); cv_pix(s, 32, 7, COL_GOLD);
    }
}

static const uint8_t kNpcRoof[4][3] = {
    { 226, 110, 96 }, { 96, 170, 220 }, { 120, 190, 120 }, { 200, 130, 210 }
};
static void build_npchouse(Sprite *s, int v)
{
    uint16_t wall = RGB8(246, 236, 214), line = RGB8(150, 130, 110);
    uint16_t roof = RGB8(kNpcRoof[v][0], kNpcRoof[v][1], kNpcRoof[v][2]), roof_d = gfx_shade(roof, 4, 5);
    cv_fill_rect(s, 27, 3, 5, 10, RGB8(176, 112, 92));
    cv_round_rect(s, 4, 20, 32, 20, 2, wall); cv_rect(s, 4, 20, 32, 20, line);
    cv_roof(s, 20, 4, 21, 12, 42, roof, roof_d);
    cv_round_rect(s, 15, 27, 10, 13, 2, RGB8(140, 92, 60));
    cv_fill_rect(s, 22, 33, 2, 2, COL_GOLD);
    cv_fill_rect(s, 7, 25, 6, 6, RGB8(110, 84, 66)); cv_fill_rect(s, 8, 26, 4, 4, RGB8(150, 214, 244));
    cv_fill_rect(s, 27, 25, 6, 6, RGB8(110, 84, 66)); cv_fill_rect(s, 28, 26, 4, 4, RGB8(150, 214, 244));
    cv_fill_rect(s, 5, 40, 30, 2, RGB8(204, 194, 178));
    cv_doorstep(s, 15, 39, 10, RGB8(160, 120, 90));
    cv_fill_rect(s, 26, 2, 7, 2, RGB8(120, 74, 62));
}

static uint16_t rgb_shade_local(uint16_t c) { return gfx_shade(c, 8, 10); }
static void build_shop_front(Sprite *s, uint16_t roof, uint16_t roof_d, uint16_t awning, int motif)
{
    /* generic 44x44 shop; motif: 0 mart, 1 museum, 2 cafe, 3 clothes, 4 post */
    uint16_t wall = (motif == 1) ? RGB8(240, 234, 222) : RGB8(250, 240, 214);
    uint16_t line = RGB8(150, 130, 100);
    if (motif == 1) {
        cv_fill_rect(s, 6, 10, 36, 32, wall); cv_rect(s, 6, 10, 36, 32, line);
        cv_roof(s, 24, 3, 11, 22, 48, roof, roof_d);
        cv_fill_rect(s, 10, 14, 4, 22, RGB8(250, 248, 240)); cv_rect(s, 10, 14, 4, 22, line);
        cv_fill_rect(s, 18, 14, 4, 22, RGB8(250, 248, 240)); cv_rect(s, 18, 14, 4, 22, line);
        cv_fill_rect(s, 26, 14, 4, 22, RGB8(250, 248, 240)); cv_rect(s, 26, 14, 4, 22, line);
        cv_fill_rect(s, 32, 14, 4, 22, RGB8(250, 248, 240)); cv_rect(s, 32, 14, 4, 22, line);
        cv_fill_rect(s, 8, 6, 32, 3, RGB8(228, 200, 130));
        cv_fill_rect(s, 4, 42, 40, 2, RGB8(214, 204, 186));
        cv_doorstep(s, 13, 40, 22, RGB8(200, 170, 110));
        return;
    }
    cv_round_rect(s, 3, 18, 42, 24, 2, wall); cv_rect(s, 3, 18, 42, 24, line);
    cv_roof(s, 24, 2, 18, 18, 48, roof, roof_d);
    /* awning stripes */
    { int x; for (x = 6; x < 42; x++) cv_fill_rect(s, x, 19, 1, 4, ((x / 4) & 1) ? awning : RGB8(255, 250, 240)); }
    cv_round_rect(s, 18, 29, 12, 13, 1, RGB8(120, 90, 70));
    cv_fill_rect(s, 27, 35, 2, 2, COL_GOLD);
    cv_fill_rect(s, 6, 28, 8, 7, RGB8(110, 84, 66)); cv_fill_rect(s, 7, 29, 6, 5, RGB8(160, 220, 250));
    cv_fill_rect(s, 34, 28, 8, 7, RGB8(110, 84, 66)); cv_fill_rect(s, 35, 29, 6, 5, RGB8(160, 220, 250));
    if (motif == 2) { /* coffee cup sign */
        cv_fill_rect(s, 20, 7, 10, 7, RGB8(255, 250, 240)); cv_rect(s, 20, 7, 10, 7, RGB8(120, 80, 50));
        cv_fill_rect(s, 30, 9, 3, 3, RGB8(255, 250, 240)); cv_fill_rect(s, 22, 9, 6, 3, RGB8(120, 70, 40));
    } else if (motif == 3) { /* shirt sign */
        cv_fill_rect(s, 19, 6, 12, 9, RGB8(255, 150, 200)); cv_fill_rect(s, 17, 8, 4, 4, RGB8(255, 150, 200)); cv_fill_rect(s, 29, 8, 4, 4, RGB8(255, 150, 200));
    } else if (motif == 4) { /* envelope sign */
        cv_fill_rect(s, 18, 7, 14, 9, RGB8(255, 255, 255)); cv_rect(s, 18, 7, 14, 9, RGB8(200, 70, 70));
        cv_fill_rect(s, 19, 8, 6, 1, RGB8(200, 70, 70)); cv_fill_rect(s, 25, 8, 6, 1, RGB8(200, 70, 70));
    } else { /* mart basket */
        cv_fill_rect(s, 18, 7, 14, 8, RGB8(255, 214, 90)); cv_rect(s, 18, 7, 14, 8, RGB8(150, 100, 40));
        cv_fill_rect(s, 21, 9, 2, 4, RGB8(150, 100, 40)); cv_fill_rect(s, 25, 9, 2, 4, RGB8(150, 100, 40)); cv_fill_rect(s, 29, 9, 2, 4, RGB8(150, 100, 40));
    }
    cv_fill_rect(s, 4, 42, 40, 2, RGB8(204, 194, 178));
    cv_doorstep(s, 18, 41, 12, awning);
    cv_fill_rect(s, 20, 1, 8, 2, rgb_shade_local(roof_d));
}

static void build_mart(Sprite *s, int tier)
{
    if (tier == 1) build_shop_front(s, RGB8(88, 176, 120), RGB8(56, 128, 88), RGB8(255, 214, 90), 0);
    else if (tier == 2) {
        build_shop_front(s, RGB8(70, 150, 220), RGB8(44, 106, 170), RGB8(120, 220, 250), 0);
        cv_fill_rect(s, 36, 1, 6, 5, RGB8(255, 230, 120));
    } else {
        build_shop_front(s, RGB8(200, 90, 190), RGB8(140, 50, 140), RGB8(255, 150, 220), 0);
        cv_fill_rect(s, 2, 14, 44, 4, RGB8(255, 224, 120));
        cv_fill_rect(s, 4, 2, 4, 6, RGB8(255, 224, 120)); cv_fill_rect(s, 42, 2, 4, 6, RGB8(255, 224, 120));
    }
}

static void build_pwp_sprite(Sprite *s, int kind)
{
    switch (kind) {
        case PWP_FOUNTAIN: {
            uint16_t st = RGB8(210, 206, 200), st_d = RGB8(160, 156, 150);
            cv_fill_ellipse(s, 16, 30, 15, 4, st_d);
            cv_fill_rect(s, 4, 22, 25, 8, st);
            cv_fill_ellipse(s, 16, 22, 12, 3, st);
            cv_fill_ellipse(s, 16, 21, 9, 2, RGB8(110, 190, 240));
            cv_fill_rect(s, 14, 8, 4, 14, st);
            cv_fill_ellipse(s, 16, 8, 7, 2, st);
            cv_fill_ellipse(s, 16, 7, 5, 1, RGB8(150, 220, 255));
            cv_fill_rect(s, 15, 1, 2, 7, RGB8(190, 236, 255));
            break;
        }
        case PWP_LAMP: {
            cv_fill_rect(s, 5, 30, 2, 0, 0);
            cv_fill_rect(s, 4, 14, 3, 20, RGB8(90, 100, 120));
            cv_fill_rect(s, 2, 32, 7, 2, RGB8(70, 80, 100));
            cv_fill_circle(s, 5, 11, 5, RGB8(255, 232, 150));
            cv_fill_circle(s, 5, 11, 3, RGB8(255, 250, 220));
            cv_fill_rect(s, 1, 8, 9, 2, RGB8(70, 80, 100));
            break;
        }
        case PWP_BENCH: {
            cv_fill_rect(s, 2, 10, 24, 4, RGB8(170, 110, 60));
            cv_fill_rect(s, 2, 15, 24, 3, RGB8(190, 130, 76));
            cv_fill_rect(s, 3, 18, 3, 5, RGB8(90, 70, 60)); cv_fill_rect(s, 22, 18, 3, 5, RGB8(90, 70, 60));
            cv_fill_rect(s, 2, 5, 24, 4, RGB8(170, 110, 60));
            break;
        }
        case PWP_FLOWERCLOCK: {
            cv_fill_ellipse(s, 16, 24, 15, 7, RGB8(120, 190, 110));
            cv_fill_circle(s, 16, 18, 12, RGB8(250, 248, 236));
            cv_fill_circle(s, 16, 18, 10, RGB8(255, 250, 240));
            cv_fill_rect(s, 16, 11, 1, 8, RGB8(80, 60, 60)); cv_fill_rect(s, 16, 18, 6, 1, RGB8(80, 60, 60));
            cv_fill_circle(s, 4, 24, 2, RGB8(255, 140, 180)); cv_fill_circle(s, 28, 24, 2, RGB8(255, 214, 90));
            cv_fill_circle(s, 16, 30, 2, RGB8(180, 140, 255));
            break;
        }
        case PWP_CAMP: {
            uint16_t t = RGB8(240, 150, 70), td = RGB8(190, 100, 44);
            cv_roof(s, 12, 14, 32, 4, 22, t, td);
            cv_fill_rect(s, 9, 24, 6, 8, RGB8(80, 56, 40));
            cv_fill_rect(s, 8, 2, 1, 12, RGB8(120, 90, 60));
            cv_fill_rect(s, 8, 2, 8, 3, RGB8(240, 90, 90));
            /* campfire */
            cv_fill_rect(s, 26, 31, 10, 2, RGB8(120, 84, 60));
            cv_fill_circle(s, 31, 27, 4, RGB8(255, 150, 50));
            cv_fill_circle(s, 31, 27, 2, RGB8(255, 236, 140));
            cv_fill_rect(s, 30, 20, 2, 4, RGB8(255, 200, 80));
            break;
        }
        case PWP_STONEBRIDGE:
            cv_fill_rect(s, 4, 8, 5, 14, RGB8(190, 190, 190)); cv_fill_rect(s, 4, 6, 5, 3, RGB8(150, 150, 150));
            break;
        case PWP_LIGHTHOUSE: {
            uint16_t w = RGB8(250, 246, 236), r = RGB8(230, 80, 80);
            int y;
            for (y = 14; y < 48; y++) {
                int wd = 8 + (y - 14) / 4;
                cv_fill_rect(s, 12 - wd / 2, y, wd, 1, ((y / 5) & 1) ? r : w);
            }
            cv_fill_rect(s, 7, 10, 10, 5, RGB8(70, 80, 100));
            cv_fill_circle(s, 12, 10, 4, RGB8(255, 236, 150));
            cv_fill_rect(s, 6, 4, 12, 3, r);
            cv_fill_rect(s, 11, 0, 2, 4, RGB8(70, 80, 100));
            cv_fill_rect(s, 8, 48, 9, 3, RGB8(150, 150, 150));
            break;
        }
        default: { /* golden bell tower */
            uint16_t g = RGB8(250, 214, 90), gd = RGB8(190, 150, 50), br = RGB8(210, 180, 120);
            cv_fill_rect(s, 7, 18, 10, 26, br); cv_fill_rect(s, 6, 42, 12, 4, gd);
            cv_fill_rect(s, 5, 12, 14, 4, gd);
            cv_fill_rect(s, 7, 10, 10, 3, g);
            cv_roof(s, 12, 2, 11, 6, 16, g, gd);
            cv_fill_rect(s, 10, 14, 4, 5, g); cv_fill_circle(s, 12, 19, 2, gd);
            cv_fill_rect(s, 11, 0, 2, 4, g);
            break;
        }
    }
}

static void build_tree(Sprite *s, int v)
{
    uint16_t g1 = (v == 0) ? RGB8(74, 168, 82) : (v == 1 ? RGB8(58, 148, 92) : (v == 2 ? RGB8(160, 152, 62) : RGB8(118, 146, 128)));
    uint16_t dark = gfx_shade(g1, 5, 11), lite = gfx_mix(g1, RGB8(255, 250, 180), 5);
    uint16_t tr = RGB8(126, 88, 60), trd = RGB8(92, 62, 42), trl = RGB8(160, 118, 84);
    /* curved bark stripe + flared base */
    cv_fill_rect(s, 13, 24, 4, 14, tr);
    cv_fill_rect(s, 13, 24, 1, 14, trl); cv_fill_rect(s, 16, 24, 1, 14, trd);
    cv_pix(s, 14, 28, trd); cv_pix(s, 15, 31, trd); cv_pix(s, 14, 34, trd);
    cv_fill_rect(s, 12, 36, 6, 2, trd);
    /* canopy: dark underside -> mid body -> sunlit crown */
    cv_fill_circle(s, 15, 20, 12, dark); cv_fill_circle(s, 8, 22, 7, dark); cv_fill_circle(s, 22, 22, 7, dark);
    cv_fill_circle(s, 15, 17, 11, g1); cv_fill_circle(s, 9, 19, 6, g1); cv_fill_circle(s, 21, 19, 6, g1);
    cv_fill_circle(s, 13, 12, 7, lite); cv_fill_circle(s, 9, 15, 4, lite); cv_fill_circle(s, 19, 13, 2, lite);
    cv_fill_circle(s, 15, 23, 2, dark); cv_fill_circle(s, 22, 22, 2, dark);
}
static void build_fruit_tree(Sprite *s, int item)
{
    uint16_t g1 = RGB8(74, 168, 82), dark = RGB8(40, 92, 52), lite = RGB8(170, 232, 150);
    uint16_t tr = RGB8(126, 88, 60), trd = RGB8(92, 62, 42);
    uint16_t fc = RGB8(240, 70, 70);
    if (item == IT_PEAR) fc = RGB8(220, 226, 90);
    else if (item == IT_ORANGE) fc = RGB8(255, 150, 50);
    else if (item == IT_PEACH) fc = RGB8(255, 160, 160);
    cv_fill_rect(s, 13, 24, 4, 14, tr); cv_fill_rect(s, 16, 24, 1, 14, trd);
    cv_pix(s, 14, 29, trd); cv_pix(s, 14, 33, trd);
    cv_fill_rect(s, 12, 36, 6, 2, trd);
    cv_fill_circle(s, 15, 20, 12, dark); cv_fill_circle(s, 8, 22, 7, dark); cv_fill_circle(s, 22, 22, 7, dark);
    cv_fill_circle(s, 15, 17, 11, g1); cv_fill_circle(s, 9, 19, 6, g1); cv_fill_circle(s, 21, 19, 6, g1);
    cv_fill_circle(s, 12, 12, 6, lite);
    cv_fill_circle(s, 11, 14, 2, fc); cv_fill_circle(s, 19, 17, 2, fc); cv_fill_circle(s, 14, 21, 2, fc);
    cv_pix(s, 10, 13, RGB8(255, 255, 220)); cv_pix(s, 18, 16, RGB8(255, 255, 220));
}
static void build_palm(Sprite *s)
{
    uint16_t tr = RGB8(150, 112, 70), trd = RGB8(108, 78, 48), trl = RGB8(190, 150, 100);
    uint16_t lfd = RGB8(30, 110, 62), lf = RGB8(60, 170, 90), lfl = RGB8(150, 226, 140);
    int i;
    for (i = 0; i < 20; i++) {
        cv_fill_rect(s, 14 + i / 8, 22 + i, 4, 1, (i & 3) ? tr : trd);
        cv_pix(s, 14 + i / 8, 22 + i, trl);
    }
    cv_fill_rect(s, 13, 12, 2, 12, lf); cv_fill_rect(s, 18, 12, 2, 12, lfd);
    cv_fill_rect(s, 9, 16, 8, 2, lf); cv_fill_rect(s, 9, 18, 6, 1, lfd);
    cv_fill_rect(s, 16, 16, 9, 2, lf); cv_fill_rect(s, 19, 18, 6, 1, lfd);
    cv_fill_rect(s, 5, 20, 9, 2, lf); cv_fill_rect(s, 5, 22, 6, 1, lfd);
    cv_fill_rect(s, 19, 20, 9, 2, lfd); cv_fill_rect(s, 22, 22, 6, 1, lfd);
    cv_fill_rect(s, 10, 13, 6, 2, lfl); cv_fill_rect(s, 13, 15, 5, 1, lf);
    cv_fill_circle(s, 16, 20, 3, trd); cv_fill_circle(s, 15, 19, 2, tr);
    cv_fill_circle(s, 13, 24, 2, RGB8(120, 80, 40)); cv_fill_circle(s, 18, 24, 2, RGB8(120, 80, 40));
}
static void build_flower(Sprite *s, int col)
{
    uint16_t pc = col == 0 ? RGB8(255, 120, 150) : (col == 1 ? RGB8(255, 214, 90) : (col == 2 ? RGB8(180, 140, 255) : RGB8(255, 250, 250)));
    uint16_t st = RGB8(80, 170, 90);
    cv_fill_rect(s, 4, 6, 1, 6, st);
    cv_fill_rect(s, 2, 9, 2, 1, st); cv_fill_rect(s, 5, 10, 2, 1, st);
    cv_fill_circle(s, 4, 4, 3, pc); cv_fill_circle(s, 4, 4, 1, RGB8(255, 236, 140));
}
static void build_sprout(Sprite *s)
{
    cv_fill_rect(s, 4, 4, 1, 4, RGB8(80, 170, 90));
    cv_fill_rect(s, 2, 3, 2, 2, RGB8(100, 190, 100)); cv_fill_rect(s, 5, 2, 2, 2, RGB8(100, 190, 100));
}
static void build_weed(Sprite *s)
{
    uint16_t w = RGB8(110, 140, 70);
    cv_fill_rect(s, 4, 4, 1, 6, w); cv_fill_rect(s, 2, 6, 2, 1, w); cv_fill_rect(s, 5, 5, 2, 1, w);
    cv_fill_rect(s, 7, 3, 1, 7, gfx_shade(w, 8, 10)); cv_fill_rect(s, 7, 1, 2, 1, w);
}
static void build_digspot(Sprite *s)
{
    uint16_t c = RGB8(96, 76, 60);
    cv_fill_rect(s, 1, 3, 10, 1, c); cv_fill_rect(s, 2, 2, 3, 1, c); cv_fill_rect(s, 7, 4, 3, 1, c);
    cv_fill_rect(s, 3, 4, 2, 1, c); cv_fill_rect(s, 6, 2, 3, 1, c); cv_fill_rect(s, 5, 5, 2, 1, c);
    cv_fill_rect(s, 4, 1, 4, 1, RGB8(70, 54, 42));
}
static void build_sign(Sprite *s)
{
    cv_fill_rect(s, 4, 6, 2, 8, RGB8(140, 100, 60));
    cv_fill_rect(s, 1, 1, 8, 6, RGB8(230, 214, 180)); cv_rect(s, 1, 1, 8, 6, RGB8(120, 90, 60));
    cv_fill_rect(s, 3, 3, 4, 1, RGB8(120, 90, 60));
}
static void build_bug(Sprite *s, int v)
{
    uint16_t c = v == 0 ? RGB8(255, 230, 120) : (v == 1 ? RGB8(150, 220, 255) : RGB8(250, 250, 250));
    cv_fill_circle(s, 4, 4, 2, RGB8(70, 60, 60));
    cv_fill_rect(s, 1, 3, 2, 2, c); cv_fill_rect(s, 5, 3, 2, 2, c);
    cv_fill_circle(s, 4, 1, 1, c);
}

static void build_sprites(void)
{
    int c, e, col, i;
    for (c = 0; c < CONS_TOTAL; c++) for (e = 0; e < 4; e++) {
        s_pickle[c][e] = spr_make(20, 24);
        build_pickle(&s_pickle[c][e], c, e);
    }
    for (col = 0; col < PC_COUNT; col++) {
        for (e = 0; e < 2; e++) {
            s_player[col][0][e] = spr_make(20, 26);
            s_player[col][1][e] = spr_make(20, 26);
            s_player[col][2][e] = spr_make(20, 26);
            s_player[col][3][e] = spr_make(20, 26);
            build_player(&s_player[col][0][e], col, 0, e, 0, 0, 0);
            build_player(&s_player[col][1][e], col, 1, e, 0, 0, 0);
            build_player(&s_player[col][2][e], col, 2, e, 0, 0, 0);
            mirror_sprite(&s_player[col][2][e], &s_player[col][3][e]);
        }
    }
    s_townhall = spr_make(52, 46); build_townhall(&s_townhall);
    for (i = 0; i < 4; i++) { s_phouse[i] = spr_make(52, 46); build_player_house(&s_phouse[i], i); }
    for (i = 0; i < 4; i++) { s_npchouse[i] = spr_make(40, 44); build_npchouse(&s_npchouse[i], i); }
    for (i = 0; i < 3; i++) { s_mart[i] = spr_make(48, 46); build_mart(&s_mart[i], i + 1); }
    s_museum = spr_make(48, 46); build_shop_front(&s_museum, RGB8(200, 170, 110), RGB8(150, 120, 70), RGB8(200, 170, 110), 1);
    s_cafe = spr_make(48, 46); build_shop_front(&s_cafe, RGB8(150, 96, 66), RGB8(104, 64, 44), RGB8(255, 200, 140), 2);
    s_clothes = spr_make(48, 46); build_shop_front(&s_clothes, RGB8(230, 120, 180), RGB8(170, 70, 130), RGB8(255, 160, 210), 3);
    s_post = spr_make(48, 46); build_shop_front(&s_post, RGB8(226, 80, 80), RGB8(166, 50, 50), RGB8(250, 120, 120), 4);
    for (i = 0; i < 3; i++) {
        uint16_t pc = i == 0 ? RGB8(90, 170, 240) : (i == 1 ? RGB8(110, 210, 130) : RGB8(220, 180, 110));
        s_booth[i] = spr_make(24, 26);
        cv_fill_rect(&s_booth[i], 3, 12, 18, 12, RGB8(246, 236, 214)); cv_rect(&s_booth[i], 3, 12, 18, 12, RGB8(140, 120, 100));
        cv_roof(&s_booth[i], 12, 4, 13, 8, 24, pc, gfx_shade(pc, 4, 5));
        cv_fill_rect(&s_booth[i], 8, 16, 8, 8, RGB8(110, 80, 60));
    }
    s_stand = spr_make(24, 26);
    cv_fill_rect(&s_stand, 3, 12, 18, 12, RGB8(246, 236, 214)); cv_rect(&s_stand, 3, 12, 18, 12, RGB8(140, 120, 100));
    cv_roof(&s_stand, 12, 4, 13, 8, 24, RGB8(250, 214, 90), RGB8(190, 150, 50));
    cv_fill_circle(&s_stand, 12, 17, 3, RGB8(255, 224, 110));
    for (i = 0; i < PWP_COUNT; i++) { s_pwp[i] = spr_make(34, 52); build_pwp_sprite(&s_pwp[i], i); }
    for (i = 0; i < 4; i++) { s_tree[i] = spr_make(30, 38); build_tree(&s_tree[i], i); }
    s_palm = spr_make(32, 42); build_palm(&s_palm);
    for (i = 0; i < 5; i++) { s_fruittree[i] = spr_make(30, 38); build_fruit_tree(&s_fruittree[i], IT_APPLE + i); }
    for (i = 0; i < 4; i++) { s_flower[i] = spr_make(9, 12); build_flower(&s_flower[i], i); }
    s_sprout = spr_make(8, 8); build_sprout(&s_sprout);
    s_weed = spr_make(10, 10); build_weed(&s_weed);
    s_dig = spr_make(12, 7); build_digspot(&s_dig);
    s_sign = spr_make(10, 14); build_sign(&s_sign);
    for (i = 0; i < 3; i++) { s_bug[i] = spr_make(8, 6); build_bug(&s_bug[i], i); }
    spr_ready = 1;
}

/* ====================================================================== */
/*  seasonal tile textures (16x16)                                         */
/* ====================================================================== */
static uint16_t tile_tex[T_KIND_COUNT][16][16];
static uint16_t water_tex[2][16][16];
static uint16_t sea_tex[2][16][16];
static int tex_season = -1;

static void build_textures(int season)
{
    int y, x;
    uint16_t grass, grass2, flowerc, path, plaza, plaza2, soil, sand, wood, wood2, railc, railm;
    switch (season) {
        case SEASON_SUMMER: grass = RGB8(84, 184, 88); grass2 = RGB8(64, 158, 72); flowerc = RGB8(255, 240, 150); break;
        case SEASON_AUTUMN: grass = RGB8(210, 160, 70); grass2 = RGB8(180, 124, 50); flowerc = RGB8(240, 100, 60); break;
        case SEASON_WINTER: grass = RGB8(226, 236, 246); grass2 = RGB8(196, 212, 232); flowerc = RGB8(255, 255, 255); break;
        default: grass = RGB8(112, 208, 104); grass2 = RGB8(88, 184, 88); flowerc = RGB8(255, 150, 190); break;
    }
    path = RGB8(214, 184, 134); plaza = RGB8(206, 206, 190); plaza2 = RGB8(180, 180, 166);
    soil = RGB8(150, 114, 82); sand = RGB8(242, 226, 170);
    wood = RGB8(196, 146, 96); wood2 = RGB8(150, 110, 70);
    railc = RGB8(150, 140, 130); railm = RGB8(96, 88, 84);
    for (y = 0; y < 16; y++) for (x = 0; x < 16; x++) {
        uint32_t h = h32((uint32_t)(x * 31 + y * 131 + season * 977));
        uint16_t c;
        /* grass with speckles */
        c = grass;
        if ((h & 31u) == 0u) c = grass2;
        if ((h & 127u) == 3u) c = flowerc;
        tile_tex[T_GRASS][y][x] = c;
        tile_tex[T_MEADOW][y][x] = ((h & 7u) < 2u) ? grass2 : (uint16_t)gfx_mix(grass, RGB8(20, 80, 30), 3);
        /* plaza stone tiles */
        c = ((x & 7) == 0 || (y & 7) == 0) ? plaza2 : plaza;
        if ((h & 63u) == 1u) c = RGB8(224, 224, 210);
        tile_tex[T_STONE][y][x] = c;
        /* dirt path */
        c = path;
        if ((h & 31u) == 0u) c = RGB8(236, 208, 156);
        if ((h & 63u) == 5u) c = RGB8(190, 158, 110);
        tile_tex[T_DIRT][y][x] = c;
        /* soil bed */
        c = soil;
        if ((y & 3) == 0) c = RGB8(128, 96, 68);
        if ((h & 31u) == 2u) c = RGB8(168, 132, 98);
        tile_tex[T_SOIL][y][x] = c;
        /* sand */
        c = sand;
        if ((h & 31u) == 0u) c = RGB8(226, 208, 150);
        if ((h & 63u) == 9u) c = RGB8(255, 242, 200);
        tile_tex[T_SAND][y][x] = c;
        /* wood bridge */
        c = wood;
        if ((x & 3) == 0) c = wood2;
        if (y == 0 || y == 15) c = RGB8(120, 88, 60);
        tile_tex[T_BRIDGE][y][x] = c;
        /* pier: pale wood */
        c = RGB8(214, 170, 116);
        if ((x & 3) == 0) c = RGB8(170, 128, 84);
        if (y == 0 || y == 15) c = RGB8(140, 100, 70);
        tile_tex[T_PIER][y][x] = c;
        /* rail crossing */
        c = RGB8(120, 100, 90);
        if ((y % 8) == 2 || (y % 8) == 3) c = railm;
        if ((x & 3) == 1 && y % 8 >= 1 && y % 8 <= 4) c = railc;
        tile_tex[T_RAIL][y][x] = c;
        tile_tex[T_TREE][y][x] = grass2;
        tile_tex[T_HOUSE][y][x] = grass2;
        /* river water: two animation frames */
        {
            uint16_t w0 = RGB8(72, 150, 230), w1 = RGB8(58, 132, 214);
            if (y == 3 && ((x + 1) % 8) < 4) w0 = RGB8(130, 200, 250);
            if (y == 10 && ((x + 4) % 8) < 4) w0 = RGB8(110, 186, 244);
            if ((h & 127u) == 2u) w0 = RGB8(180, 226, 255);
            if (y == 6 && ((x + 5) % 8) < 3) w1 = RGB8(126, 196, 248);
            if (y == 13 && ((x + 2) % 8) < 4) w1 = RGB8(100, 178, 240);
            water_tex[0][y][x] = w0; water_tex[1][y][x] = w1;
        }
        {
            uint16_t s0 = RGB8(46, 188, 200), s1 = RGB8(40, 170, 190);
            if (y == 3 && ((x + 1) % 8) < 4) s0 = RGB8(120, 228, 232);
            if (y == 10 && ((x + 4) % 8) < 4) s0 = RGB8(104, 220, 228);
            if ((h & 127u) == 2u) s0 = RGB8(152, 240, 242);
            if (y == 8 && ((x + 2) % 8) < 4) s1 = RGB8(96, 214, 224);
            if (y == 13 && ((x + 3) % 8) < 2) s1 = RGB8(150, 238, 240);
            sea_tex[0][y][x] = s0; sea_tex[1][y][x] = s1;
        }
    }
    tex_season = season;
}

/* ====================================================================== */
/*  rolling-log projection                                                 */
/* ====================================================================== */
#define RL_F        160
#define RL_HOR      130
#define RL_HC       85
#define RL_R        300
#define RL_D0       140
#define RL_CAM_BACK 60
#define RL_ARCH_A   34
#define RL_LUT      512

static int32_t rl_z_q8[RL_LUT + 2];
static int32_t rl_y_q8[RL_LUT + 2];
static int32_t rl_s_max_q8;
static int32_t dx2_tab[VIEW_W];
static int32_t curve_q[VIEW_H];
static int32_t row_z_q8[VIEW_H];
static int32_t row_wy_q8[VIEW_H];
static int32_t row_step_q16[VIEW_H];

static double rl_dcos(double x)
{
    double x2 = x * x, term = 1.0, sum = 1.0;
    int n;
    for (n = 1; n < 16; n++) { term *= -x2 / (double)((2 * n - 1) * (2 * n)); sum += term; }
    return sum;
}
static double rl_dsin(double x)
{
    double x2 = x * x, term = x, sum = x;
    int n;
    for (n = 1; n < 16; n++) { term *= -x2 / (double)((2 * n) * (2 * n + 1)); sum += term; }
    return sum;
}
static void build_rl_lut(void)
{
    double alpha_max = 0.0, best_y = 1e9;
    int i;
    for (i = 0; i <= 2000; i++) {
        double al = (double)i / 2000.0 * 3.14159265 * 0.98;
        double Z = RL_D0 + RL_R * (1.0 - rl_dcos(al));
        double Y = RL_R * rl_dsin(al);
        double y = RL_HOR - RL_F * (Y - RL_HC) / Z;
        if (y < best_y) { best_y = y; alpha_max = al; }
    }
    for (i = 0; i <= RL_LUT; i++) {
        double al = alpha_max * (double)i / (double)RL_LUT;
        double Z = RL_D0 + RL_R * (1.0 - rl_dcos(al));
        double Y = RL_R * rl_dsin(al);
        double y = RL_HOR - RL_F * (Y - RL_HC) / Z;
        rl_z_q8[i] = (int32_t)(Z * 256.0 + 0.5);
        rl_y_q8[i] = (int32_t)(y * 256.0 + 0.5);
    }
    rl_z_q8[RL_LUT + 1] = rl_z_q8[RL_LUT];
    rl_y_q8[RL_LUT + 1] = rl_y_q8[RL_LUT];
    rl_s_max_q8 = (int32_t)(RL_R * alpha_max * 256.0);
    for (i = 0; i < VIEW_W; i++) { int d = i - 128; dx2_tab[i] = d * d; }
    for (i = 0; i < VIEW_H; i++) {
        double g;
        if (i < 60) g = 1.0;
        else if (i >= 150) g = 0.0;
        else g = (double)(150 - i) / 90.0;
        curve_q[i] = (int32_t)(4.0 * RL_ARCH_A * g);
    }
}
static void render_ensure_init(void)
{
    if (!spr_ready) {
        build_sprites();
        build_rl_lut();
    }
}
static void rl_build_rows(int py)
{
    int yy, i;
    int32_t cam_base_q8 = (py + RL_CAM_BACK) << 8;
    int32_t prev_y = rl_y_q8[0], prev_z = rl_z_q8[0], prev_s = 0;
    for (yy = 0; yy < VIEW_H; yy++) { row_z_q8[yy] = -1; row_wy_q8[yy] = 0; }
    for (i = 1; i <= RL_LUT; i++) {
        int32_t y = rl_y_q8[i], z = rl_z_q8[i];
        int32_t s = (int32_t)(((int64_t)rl_s_max_q8 * i) / RL_LUT);
        if (y < prev_y) {
            int y0 = (y + 255) >> 8, y1 = prev_y >> 8;
            if (y0 < 0) y0 = 0;
            if (y1 > VIEW_H - 1) y1 = VIEW_H - 1;
            for (yy = y0; yy <= y1; yy++) {
                int32_t den = prev_y - y, t_q8;
                if (den <= 0) continue;
                t_q8 = ((prev_y - (yy << 8)) << 8) / den;
                row_z_q8[yy] = prev_z + (((z - prev_z) * t_q8) >> 8);
                row_wy_q8[yy] = cam_base_q8 - (prev_s + (((s - prev_s) * t_q8) >> 8));
            }
            prev_y = y; prev_z = z; prev_s = s;
        }
    }
    for (yy = 0; yy < VIEW_H; yy++) row_step_q16[yy] = (row_z_q8[yy] > 0) ? ((row_z_q8[yy] << 8) / RL_F) : 0;
}
static int rl_project(int cam_x_q8, int py, int wx, int wy, int *sx, int *by, int *scale_q8)
{
    int cam_base_q8 = (py + RL_CAM_BACK) << 8;
    int s_q8 = cam_base_q8 - wy * 256;
    int idx_q8, idx, frac, x, yc, arch;
    int32_t z_q8, y_q8;
    if (s_q8 <= 0 || s_q8 >= rl_s_max_q8) return 0;
    idx_q8 = (int)(((int64_t)s_q8 * RL_LUT << 8) / rl_s_max_q8);
    idx = idx_q8 >> 8;
    if (idx < 0) idx = 0;
    if (idx >= RL_LUT) idx = RL_LUT - 1;
    frac = idx_q8 & 255;
    z_q8 = rl_z_q8[idx] + (((rl_z_q8[idx + 1] - rl_z_q8[idx]) * frac) >> 8);
    y_q8 = rl_y_q8[idx] + (((rl_y_q8[idx + 1] - rl_y_q8[idx]) * frac) >> 8);
    if (z_q8 <= 0) return 0;
    x = 128 + (int)(((int64_t)(wx * 256 - cam_x_q8) * RL_F) / z_q8);
    yc = y_q8 >> 8;
    if (yc < 0) yc = 0;
    if (yc > VIEW_H - 1) yc = VIEW_H - 1;
    arch = (dx2_tab[x < 0 ? 0 : (x > VIEW_W - 1 ? VIEW_W - 1 : x)] * curve_q[yc]) >> 16;
    if (sx) *sx = x;
    if (by) *by = (y_q8 >> 8) + arch;
    if (scale_q8) *scale_q8 = (RL_F * 65536) / z_q8;
    return z_q8;
}

/* ------------------------------------------------------------ sky -------- */
static void world_sky(int phase, int season, int weather, uint16_t *top, uint16_t *mid, uint16_t *bot)
{
    if (phase == TIME_SUNSET) { *top = RGB8(64, 48, 128); *mid = RGB8(228, 120, 110); *bot = RGB8(255, 206, 128); }
    else if (phase == TIME_NIGHT) { *top = RGB8(8, 12, 40); *mid = RGB8(18, 28, 74); *bot = RGB8(40, 52, 110); }
    else if (phase == TIME_MORNING) {
        if (season == SEASON_WINTER) { *top = RGB8(130, 170, 230); *mid = RGB8(200, 216, 244); *bot = RGB8(244, 236, 238); }
        else { *top = RGB8(110, 160, 236); *mid = RGB8(250, 200, 170); *bot = RGB8(255, 238, 200); }
    } else { *top = RGB8(96, 176, 248); *mid = RGB8(150, 214, 255); *bot = RGB8(214, 240, 255); }
    if (weather == 1) { *top = gfx_mix(*top, RGB8(90, 100, 120), 7); *mid = gfx_mix(*mid, RGB8(120, 130, 150), 7); *bot = gfx_mix(*bot, RGB8(150, 160, 175), 7); }
    if (weather == 2) { *top = gfx_mix(*top, RGB8(170, 180, 200), 7); *mid = gfx_mix(*mid, RGB8(200, 210, 225), 7); *bot = gfx_mix(*bot, RGB8(228, 232, 240), 7); }
}
static void draw_world_sky(uint16_t *fb, const Game *g, int phase)
{
    uint16_t c0, c1, c2;
    int y, i;
    world_sky(phase, season_of(g), weather_of(g), &c0, &c1, &c2);
    for (y = 0; y < VIEW_H; y++) gfx_hline(fb, 0, VIEW_W - 1, y, (y < 96) ? gfx_mix(c0, c1, (y * 16) / 96) : gfx_mix(c1, c2, ((y - 96) * 16) / 96));
    if (phase == TIME_NIGHT) {
        for (i = 0; i < 64; i++) {
            uint32_t h = h32((uint32_t)(i * 977 + 13));
            int sx = (int)(h % VIEW_W), sy = (int)((h >> 9) % 110);
            uint16_t col = ((g->frames / 6 + i * 5) % 16 < 8) ? RGB8(240, 244, 255) : RGB8(150, 170, 230);
            if (i % 7 == 0) gfx_star4(fb, sx, sy, 2, col); else gfx_pixel(fb, sx, sy, col);
        }
    }
    if (phase == TIME_DAY) {
        gfx_fill_circle(fb, 206, 40, 18, RGB8(255, 246, 190)); gfx_fill_circle(fb, 206, 40, 13, RGB8(255, 236, 120));
    } else if (phase == TIME_SUNSET) {
        gfx_fill_circle(fb, 176, 78, 26, RGB8(255, 190, 120)); gfx_fill_circle(fb, 176, 78, 19, RGB8(255, 158, 96));
    } else if (phase == TIME_NIGHT) {
        gfx_fill_circle(fb, 208, 36, 15, RGB8(180, 196, 240)); gfx_fill_circle(fb, 208, 36, 12, RGB8(248, 244, 214));
        gfx_fill_circle(fb, 204, 33, 3, RGB8(220, 214, 186)); gfx_fill_circle(fb, 212, 40, 2, RGB8(220, 214, 186));
    } else {
        gfx_fill_circle(fb, 206, 44, 14, RGB8(255, 250, 220)); gfx_fill_circle(fb, 206, 44, 10, RGB8(255, 244, 170));
    }
    for (i = 0; i < 4; i++) {
        int cx = (int)(((int64_t)(i * 83 + g->frames / 5) % (VIEW_W + 96)) - 48);
        int cy = 14 + i * 13 + (i & 1) * 5;
        uint16_t cc = phase == TIME_DAY ? RGB8(252, 253, 255) : (phase == TIME_SUNSET ? RGB8(255, 206, 186) : (phase == TIME_NIGHT ? RGB8(52, 64, 116) : RGB8(255, 230, 220)));
        gfx_fill_circle(fb, cx, cy + 4, 8, gfx_shade(cc, 9, 10)); gfx_fill_circle(fb, cx - 10, cy + 5, 6, gfx_shade(cc, 9, 10));
        gfx_fill_circle(fb, cx + 11, cy + 5, 7, gfx_shade(cc, 9, 10)); gfx_fill_circle(fb, cx, cy + 1, 7, cc);
        gfx_fill_circle(fb, cx - 9, cy + 3, 5, cc); gfx_fill_circle(fb, cx + 10, cy + 3, 6, cc);
    }
}

/* ------------------------------------------------------------ ground ----- */
static uint8_t kind_map[MAP_H_MAX][MAP_W_MAX];
static int km_zone = -1, km_stone = -1, km_season = -1;

static void build_kind_map(const Game *g)
{
    int x, y, w = zone_w(g->zone), h = zone_h(g->zone);
    int stone = pwp_is_built(g, PWP_STONEBRIDGE) ? 1 : 0;
    for (y = 0; y < MAP_H_MAX; y++) for (x = 0; x < MAP_W_MAX; x++) kind_map[y][x] = T_GRASS;
    for (y = 0; y < h; y++) for (x = 0; x < w; x++) {
        char c = (char)map_char(g, g->zone, x, y);
        uint8_t k = (uint8_t)map_tile_kind(g, g->zone, x, y);
        if (c == 'B' && stone) k = T_BRIDGE;
        kind_map[y][x] = k;
    }
    km_zone = g->zone; km_stone = stone; km_season = season_of(g);
}
static void draw_ground(uint16_t *fb, const Game *g)
{
    int x, y;
    int cam_x_px = g->cam_x_q8 >> 8;
    int w = zone_w(g->zone), h = zone_h(g->zone);
    int isl = (g->zone == ZONE_ISLAND);
    for (y = 0; y < VIEW_H; y++) {
        int cq = curve_q[y];
        int row_off = y * VIEW_W;
        for (x = 0; x < VIEW_W; x++) {
            int arch = (dx2_tab[x] * cq) >> 16;
            int yy = y - arch;
            int32_t zq;
            int32_t wx_q16;
            int tx, ty;
            uint16_t c;
            if (yy < 0 || yy >= VIEW_H) continue;
            zq = row_z_q8[yy];
            if (zq < 0) continue;
            wx_q16 = (cam_x_px << 16) + (x - 128) * row_step_q16[yy];
            tx = (wx_q16 >> 16) >> 4;
            ty = row_wy_q8[yy] >> 12;
            if ((unsigned)tx < (unsigned)w && (unsigned)ty < (unsigned)h) {
                uint8_t kind = kind_map[ty][tx];
                int ty16 = (row_wy_q8[yy] >> 8) & 15, tx16 = (wx_q16 >> 16) & 15;
                if (kind == T_WATER) {
                    int v = ((g->frames >> 4) + tx + ty) & 1;
                    c = isl ? sea_tex[v][ty16][tx16] : water_tex[v][ty16][tx16];
                    /* shoreline foam where a water tile meets land above it */
                    if (ty > 0 && kind_map[ty - 1][tx] != T_WATER && ty16 <= 2) {
                        c = (((g->frames >> 3) + tx) & 1) ? RGB8(214, 242, 255) : RGB8(160, 220, 250);
                    }
                } else {
                    c = tile_tex[kind][ty16][tx16];
                    /* wet rim on land right below a water tile */
                    if (ty > 0 && kind_map[ty - 1][tx] == T_WATER && ty16 >= 14) c = gfx_shade(c, 9, 10);
                    /* subtle curved stone edging along dirt paths */
                    if (kind == T_DIRT) {
                        if ((tx16 < 2 && tx > 0 && kind_map[ty][tx - 1] != T_DIRT) ||
                            (tx16 > 13 && tx < w - 1 && kind_map[ty][tx + 1] != T_DIRT)) c = RGB8(150, 124, 90);
                    }
                }
            } else {
                int ty16 = (row_wy_q8[yy] >> 8) & 15, tx16 = (wx_q16 >> 16) & 15;
                if (isl) c = sea_tex[((g->frames >> 4)) & 1][ty16][tx16];
                else c = tile_tex[T_GRASS][ty16][tx16];
            }
            fb[row_off + x] = c;
        }
    }
}
static void draw_haze(uint16_t *fb, const Game *g, int phase)
{
    uint16_t hz = phase == TIME_DAY ? RGB8(196, 228, 255) : (phase == TIME_SUNSET ? RGB8(255, 196, 140) : (phase == TIME_NIGHT ? RGB8(54, 66, 128) : RGB8(255, 226, 210)));
    int x, y;
    for (y = 0; y < 112; y++) {
        int cq = curve_q[y];
        int t = ((112 - y) * 8) / 112;
        if (t <= 0) continue;
        for (x = 0; x < VIEW_W; x++) {
            int arch = (dx2_tab[x] * cq) >> 16;
            int yy = y - arch;
            if (yy < 0 || yy >= VIEW_H) continue;
            if (row_z_q8[yy] < 0) continue;
            gfx_pixel_mix(fb, x, y, hz, t);
        }
    }
    (void)g;
}

/* ------------------------------------------------------------ blitting --- */
static void blit_sprite(uint16_t *fb, const Sprite *s, int cx, int by, int scale_q8, int sway_px)
{
    int dw, dh, x0, y0, anchor, dy;
    if (!s || !s->px || s->w <= 0 || s->h <= 0) return;
    dw = (s->w * scale_q8) >> 8;
    dh = (s->h * scale_q8) >> 8;
    if (dw < 1) dw = 1;
    if (dh < 1) dh = 1;
    if (dw > 400 || dh > 400) return;
    x0 = cx - dw / 2;
    y0 = by - dh;
    anchor = (dh * 7) / 10;
    for (dy = 0; dy < dh; dy++) {
        int py = y0 + dy, sy, off = 0, base_x, dx;
        const uint16_t *row;
        uint32_t acc = 0, step;
        if (py < 0 || py >= VIEW_H) continue;
        sy = (dy * s->h) / dh;
        if (sy >= s->h) sy = s->h - 1;
        row = s->px + sy * s->w;
        if (sway_px && dy < anchor) off = (sway_px * (anchor - dy)) / anchor;
        base_x = x0 + off;
        step = ((uint32_t)s->w << 16) / (uint32_t)dw;
        for (dx = 0; dx < dw; dx++) {
            int sx = (int)(acc >> 16);
            uint16_t c;
            acc += step;
            if (sx >= s->w) sx = s->w - 1;
            c = row[sx];
            if (!c) continue;
            {
                int px = base_x + dx;
                if ((unsigned)px < VIEW_W) fb[py * VIEW_W + px] = c;
            }
        }
    }
}
/* solid-colour silhouette of a sprite (used for 3D side-wall extrusion) */
static void blit_silhouette(uint16_t *fb, const Sprite *s, int cx, int by, int scale_q8, uint16_t col)
{
    int dw, dh, x0, y0, dy;
    if (!s || !s->px || s->w <= 0 || s->h <= 0) return;
    dw = (s->w * scale_q8) >> 8;
    dh = (s->h * scale_q8) >> 8;
    if (dw < 1) dw = 1;
    if (dh < 1) dh = 1;
    if (dw > 400 || dh > 400) return;
    x0 = cx - dw / 2;
    y0 = by - dh;
    for (dy = 0; dy < dh; dy++) {
        int py = y0 + dy, sy, dx;
        const uint16_t *row;
        uint32_t acc = 0, step;
        if (py < 0 || py >= VIEW_H) continue;
        sy = (dy * s->h) / dh;
        if (sy >= s->h) sy = s->h - 1;
        if (sy < s->solid_y0) continue;   /* never extrude the roof: wall rows only */
        row = s->px + sy * s->w;
        step = ((uint32_t)s->w << 16) / (uint32_t)dw;
        for (dx = 0; dx < dw; dx++) {
            int sx = (int)(acc >> 16), px = x0 + dx;
            acc += step;
            if (sx >= s->w) sx = s->w - 1;
            if (!row[sx]) continue;
            if ((unsigned)px < VIEW_W) fb[py * VIEW_W + px] = col;
        }
    }
}

static void draw_shadow(uint16_t *fb, int cx, int by, int rx, int ry)
{
    uint16_t sh = RGB8(24, 32, 46);
    int dy;
    if (rx < 1) rx = 1;
    if (ry < 1) ry = 1;
    for (dy = -ry; dy <= ry; dy++) {
        int py = by + dy, hw, dx;
        if (py < 0 || py >= VIEW_H) continue;
        hw = rx * rx * (ry * ry - dy * dy);
        if (hw < 0) continue;
        hw = cv_isqrt(hw) / ry;
        for (dx = -hw; dx <= hw; dx++) {
            int px = cx + dx;
            if ((unsigned)px < VIEW_W) gfx_pixel_mix(fb, px, py, sh, 8);
        }
    }
}

#define ITEM_MAX 200
typedef struct {
    const Sprite *spr;
    int wx, wy, sway, flip, shadow, z, sx, by, sc, bob, lift;
    uint8_t extrude;   /* 0 none, 1 pickle/player rim, 2 building side wall */
} WorldItem;
static WorldItem items[ITEM_MAX];
static int item_n;

static void add_item2(const Game *g, const Sprite *spr, int wx, int wy, int sway, int shadow_w, int bob, int extrude)
{
    int sx, by, sc, z;
    WorldItem *it;
    if (item_n >= ITEM_MAX || !spr || !spr->px) return;
    if (wx < (g->cam_x_q8 >> 8) - 250 || wx > (g->cam_x_q8 >> 8) + 250) return;
    z = rl_project(g->cam_x_q8, g->py, wx, wy, &sx, &by, &sc);
    if (z <= 0) return;
    if (sx < -140 || sx > VIEW_W + 140) return;
    it = &items[item_n++];
    it->spr = spr; it->wx = wx; it->wy = wy; it->sway = sway; it->shadow = shadow_w;
    it->flip = 0; it->z = z; it->sx = sx; it->by = by; it->sc = sc; it->bob = bob; it->lift = 0;
    it->extrude = (uint8_t)extrude;
}
static void add_item(const Game *g, const Sprite *spr, int wx, int wy, int sway, int shadow_w, int bob)
{
    add_item2(g, spr, wx, wy, sway, shadow_w, bob, 0);
}
static void draw_items(uint16_t *fb, const Game *g)
{
    int i, j;
    for (i = 1; i < item_n; i++) {
        WorldItem key = items[i];
        j = i - 1;
        while (j >= 0 && items[j].z < key.z) { items[j + 1] = items[j]; j--; }
        items[j + 1] = key;
    }
    for (i = 0; i < item_n; i++) {
        WorldItem *it = &items[i];
        if (it->shadow > 0) {
            int rx = (it->shadow * it->sc) >> 8, ry = rx * 2 / 5;
            if (ry < 1) ry = 1;
            draw_shadow(fb, it->sx, it->by, rx, ry);
        }
        {
            int sway_px = 0;
            if (it->sway) {
                static const int8_t swt[16] = { 0, 1, 1, 2, 1, 0, -1, -1, -2, -1, 0, 1, 1, 2, 1, 0 };
                sway_px = swt[((g->frames >> 3) + (it->wx >> 4)) & 15];
            }
            if (it->extrude) {
                int off, k;
                int side = it->sx - 128;
                if (it->extrude >= 2) {
                    k = 1 + ((side < 0 ? -side : side) * 4) / 128;
                    off = (side >= 0) ? -k : k;
                } else {
                    off = (side >= 0) ? -1 : 1;
                }
                blit_silhouette(fb, it->spr, it->sx + off, it->by - it->bob, it->sc,
                                it->extrude >= 2 ? RGB8(30, 34, 54) : RGB8(36, 32, 50));
            }
            blit_sprite(fb, it->spr, it->sx, it->by - it->bob, it->sc, sway_px);
        }
    }
}

/* resident assigned to NPC-house slot (matches play.c) */
static int render_house_resident(const Game *g, int slot)
{
    int c, k = 0;
    for (c = 0; c < CONS_COUNT; c++) {
        if (c == CONS_IEUNG) continue;
        if (!(g->resident_mask & (1u << c))) continue;
        if (k == slot) return c;
        k++;
    }
    return -1;
}

static void add_structures(const Game *g)
{
    int i, z = g->zone;
    for (i = 0; i < struct_count_zone(z); i++) {
        const StructDef *sd = struct_get(g, z, i);
        const Sprite *sp = 0;
        int cx, wy;
        if (!sd) continue;
        cx = (sd->tx * 2 + sd->tw) * 8;
        wy = (sd->ty + sd->th) * 16 - 2;
        switch (sd->kind) {
            case STR_TOWNHALL: sp = &s_townhall; break;
            case STR_PLAYERHOUSE:
                if (g->flags & F_TENT) sp = &s_phouse[nl_clamp(g->house_level, 0, 3)];
                else sp = &s_sign;
                break;
            case STR_NPCHOUSE: {
                int c = render_house_resident(g, sd->arg);
                sp = c >= 0 ? &s_npchouse[c % 4] : &s_sign;
                if (c >= 0) cx = (sd->tx * 2 + sd->tw) * 8;
                break;
            }
            case STR_MART: sp = &s_mart[nl_clamp(g->mart_tier, 1, 3) - 1]; break;
            case STR_MUSEUM: sp = &s_museum; break;
            case STR_CAFE: sp = &s_cafe; break;
            case STR_CLOTHES: sp = &s_clothes; break;
            case STR_POST: sp = &s_post; break;
            case STR_BOOTH: sp = &s_booth[nl_clamp(sd->arg, 0, 2)]; break;
            case STR_STAND: sp = &s_stand; break;
            default: break;
        }
        if (sp == &s_sign) add_item(g, sp, sd->door_tx * 16 + 8, sd->door_ty * 16 + 10, 0, 4, 0);
        else add_item2(g, sp, cx, wy + 12, 0, 14, 0, 2);
    }
}

static void add_pwps(const Game *g)
{
    int i;
    if (g->zone != ZONE_VILLAGE) return;
    for (i = 0; i < PWP_SITE_COUNT; i++) {
        int tx, ty, sp, cx, wy;
        pwp_plot_info(i, &tx, &ty, &sp);
        if (i == 6) {
            if (pwp_is_built(g, PWP_STONEBRIDGE)) {
                add_item(g, &s_pwp[PWP_STONEBRIDGE], 17 * 16 + 8, 14 * 16 + 14, 0, 0, 0);
                add_item(g, &s_pwp[PWP_STONEBRIDGE], 18 * 16 + 8, 14 * 16 + 14, 0, 0, 0);
            } else {
                add_item(g, &s_sign, 16 * 16 + 12, 14 * 16 + 12, 0, 3, 0);
            }
            continue;
        }
        if (i < PWP_FREE_PLOTS) {
            if (g->plot_pwp[i] != 0xFF) {
                int k = g->plot_pwp[i];
                cx = tx * 16 + 8; wy = ty * 16 + 14;
                add_item2(g, &s_pwp[k], cx, wy, 0, 10, 0, (k == PWP_FOUNTAIN || k == PWP_FLOWERCLOCK || k == PWP_CAMP) ? 2 : 0);
                if (g->camp_visitor >= 0 && k == PWP_CAMP) {
                    add_item2(g, &s_pickle[g->camp_visitor][1], cx + 12, wy - 4, 0, 5, ((g->frames / 16) & 1) ? 1 : 0, 1);
                }
            } else add_item(g, &s_sign, tx * 16 + 8, ty * 16 + 12, 0, 3, 0);
        } else {
            if (pwp_is_built(g, sp)) add_item2(g, &s_pwp[sp], tx * 16 + 8, ty * 16 + 14, 0, 12, 0, 2);
            else add_item(g, &s_sign, tx * 16 + 8, ty * 16 + 12, 0, 3, 0);
        }
    }
    for (i = 0; i < BED_MAX; i++) {
        int wx, wy;
        if (g->fl_state[i] == 0) continue;
        flower_screen_pos(i, &wx, &wy);
        if (g->fl_state[i] == 3) add_item(g, &s_flower[g->fl_color[i] & 3], wx, wy, 1, 2, 0);
        else add_item(g, &s_sprout, wx, wy, 0, 1, 0);
    }
    for (i = 0; i < g->weed_n; i++) if (g->weeds[i].on) add_item(g, &s_weed, g->weeds[i].tx * 16 + 8, g->weeds[i].ty * 16 + 12, 0, 0, 0);
    for (i = 0; i < g->dig_n; i++) if (g->digspots[i].on) add_item(g, &s_dig, g->digspots[i].tx * 16 + 8, g->digspots[i].ty * 16 + 11, 0, 0, 0);
    for (i = 0; i < FRUIT_TREE_COUNT; i++) {
        int tx, ty, item;
        fruit_tree_tile(i, &tx, &ty, &item);
        add_item(g, &s_fruittree[nl_clamp(item - IT_APPLE, 0, 4)], tx * 16 + 8, ty * 16 + 14, 1, 9, 0);
    }
}

static void add_ambient_trees(const Game *g, int phase, int season)
{
    int x, variant = season == SEASON_AUTUMN ? 2 : (season == SEASON_WINTER ? 3 : 0);
    int maxx = zone_w(g->zone) * 16;
    int ybase = -26;
    for (x = -120; x <= maxx + 120; x += 26) {
        uint32_t h = h32((uint32_t)(x * 57 + 913 + g->zone * 17));
        add_item(g, &s_tree[(variant + (int)(h & 1)) & 3], x + (int)(h % 9) - 4, ybase - (int)((h >> 5) % 9), 1, 8, 0);
        add_item(g, &s_tree[(variant + (int)((h >> 3) & 1)) & 3], x + (int)((h >> 8) % 9) - 4, ybase - 26 - (int)((h >> 12) % 9), 1, 8, 0);
    }
    (void)phase;
}

static void add_island_palms(const Game *g)
{
    int x, y;
    for (y = 0; y < ISLAND_H; y++) for (x = 0; x < ISLAND_W; x++) {
        if (map_char(g, ZONE_ISLAND, x, y) == 'T') add_item(g, &s_palm, x * 16 + 8, y * 16 + 15, 1, 7, 0);
    }
}

static void add_actors(const Game *g)
{
    int i;
    /* companions: active NPCs in this zone */
    for (i = 0; i < CONS_TOTAL; i++) {
        int wx, wy, bob;
        if (!npc_active(g, i)) continue;
        if (npc_zone(g, i) != g->zone) continue;
        if (i == CONS_BIEUP && g->zone == ZONE_VILLAGE && (g->flags & F_MAIN_OPEN)) continue;
        if (i == CONS_BIEUP && g->zone == ZONE_MAIN && !(g->flags & F_MAIN_OPEN)) continue;
        npc_world_pos(g, i, &wx, &wy);
        bob = (((g->frames / 14) + i) % 16 < 8) ? 1 : 0;
        add_item2(g, &s_pickle[i][1], wx, wy, 0, 6, bob, 1);
    }
    /* bugs */
    for (i = 0; i < g->bug_n; i++) {
        if (!g->bugs[i].alive) continue;
        add_item(g, &s_bug[g->bugs[i].sp % 3], g->bugs[i].x, g->bugs[i].y, 0, 2, (int)(g->bugs[i].hop % 12 < 6 ? 1 : 0));
    }
    /* player */
    {
        int dir = (int)g->pdir;
        int fr = g->moving ? g->pwalk : 0;
        (void)dir;
        add_item2(g, &s_player[g->player_color][g->pdir][fr], g->px, g->py, 0, 8, 0, 1);
    }
}

static void draw_glows_world(uint16_t *fb, const Game *g, int phase)
{
    int i;
    uint16_t warm = RGB8(255, 232, 150);
    int night = (phase == TIME_NIGHT || phase == TIME_SUNSET);
    if (!night) return;
    if (g->zone == ZONE_VILLAGE) {
        for (i = 0; i < struct_count_zone(ZONE_VILLAGE); i++) {
            const StructDef *sd = struct_get(g, ZONE_VILLAGE, i);
            int wx, wy, sx, by, sc, z, k;
            if (!sd) continue;
            if (sd->kind != STR_NPCHOUSE && sd->kind != STR_PLAYERHOUSE && sd->kind != STR_TOWNHALL) continue;
            if (sd->kind == STR_PLAYERHOUSE && !(g->flags & F_TENT)) continue;
            wx = (sd->tx * 2 + sd->tw) * 8; wy = (sd->ty + sd->th) * 16 + 10;
            z = rl_project(g->cam_x_q8, g->py, wx, wy, &sx, &by, &sc);
            if (z <= 0) continue;
            for (k = 0; k < 2; k++) {
                int px = sx + ((k ? 12 : -12) * sc >> 8), py = by - ((16 * sc) >> 8);
                int w = (6 * sc) >> 8, h = (5 * sc) >> 8;
                if (w < 2) w = 2;
                if (h < 2) h = 2;
                gfx_fill_rect(fb, px, py, w, h, warm);
            }
        }
        /* lamp PWP glow */
        for (i = 0; i < PWP_FREE_PLOTS; i++) {
            if (g->plot_pwp[i] == PWP_LAMP) {
                int tx, ty, k2, sx, by, sc, z;
                pwp_plot_info(i, &tx, &ty, &k2);
                z = rl_project(g->cam_x_q8, g->py, tx * 16 + 8, ty * 16 + 10, &sx, &by, &sc);
                if (z > 0) {
                    int ly = by - ((34 * sc) >> 8);
                    gfx_circle(fb, sx, ly, 10 + ((g->frames >> 4) & 1), RGB8(255, 232, 150));
                    gfx_circle(fb, sx, ly, 14, RGB8(210, 180, 90));
                }
            }
        }
        /* 420 lighthouse beam & golden bell glow */
        if (pwp_is_built(g, PWP_LIGHTHOUSE)) {
            int sx, by, sc, z, k;
            z = rl_project(g->cam_x_q8, g->py, 24 * 16 + 8, 17 * 16 + 14, &sx, &by, &sc);
            if (z > 0) {
                int ly = by - ((46 * sc) >> 8);
                int ang = (g->frames * 3) & 255, dir = ang < 128 ? 1 : -1, span = (ang & 127) * 2;
                int lean = 48 - (span * 48) / 254;
                gfx_fill_circle(fb, sx, ly, 4 + ((g->frames >> 4) & 1), RGB8(255, 246, 180));
                for (k = -2; k <= 2; k++) gfx_line(fb, sx, ly, sx + dir * (60 + k * 8), ly - lean + k * 5, RGB8(255, 238, 160));
            }
        }
        if (pwp_is_built(g, PWP_BELL)) {
            int sx, by, sc, z, k;
            z = rl_project(g->cam_x_q8, g->py, 23 * 16 + 8, 3 * 16 + 14, &sx, &by, &sc);
            if (z > 0) {
                int ly = by - ((44 * sc) >> 8);
                for (k = 0; k < 4; k++) {
                    int off = ((g->frames / 3 + k * 17) % 21) - 10;
                    gfx_star4(fb, sx + off, ly - 6 + k * 3, 2, COL_GOLD);
                }
                gfx_circle(fb, sx, ly, 8 + ((g->frames >> 3) & 3), RGB8(255, 232, 150));
            }
        }
    }
    if (g->zone == ZONE_MAIN) {
        for (i = 0; i < struct_count_zone(ZONE_MAIN); i++) {
            const StructDef *sd = struct_get(g, ZONE_MAIN, i);
            int wx, wy, sx, by, sc, z, k;
            if (!sd) continue;
            wx = (sd->tx * 2 + sd->tw) * 8; wy = (sd->ty + sd->th) * 16 + 10;
            z = rl_project(g->cam_x_q8, g->py, wx, wy, &sx, &by, &sc);
            if (z <= 0) continue;
            for (k = 0; k < 2; k++) {
                int px = sx + ((k ? 14 : -14) * sc >> 8), py = by - ((16 * sc) >> 8);
                int w = (8 * sc) >> 8, h = (6 * sc) >> 8;
                if (w < 3) w = 3;
                if (h < 2) h = 2;
                gfx_fill_rect(fb, px, py, w, h, warm);
            }
        }
    }
}

static void draw_particles_world(uint16_t *fb, const Game *g)
{
    int i;
    for (i = 0; i < g->part_n; i++) {
        const Particle *p = &g->parts[i];
        int sx, by, sc, z;
        if (g->cs.active) break;
        z = rl_project(g->cam_x_q8, g->py, p->x, p->y, &sx, &by, &sc);
        if (z <= 0) continue;
        {
            int py = by - 30;
            if (p->kind == 1 || p->kind == 2) {
                int r = (p->kind == 1 ? 3 : 2) + ((p->life >> 2) & 1);
                if (p->life < 8) r = 1;
                gfx_star4(fb, sx, py, r, (uint16_t)p->col);
            } else gfx_star4(fb, sx, py, 2, (uint16_t)p->col);
        }
    }
}

static void draw_weather_world(uint16_t *fb, const Game *g, int phase)
{
    int w = weather_of(g), season = season_of(g), i;
    if (w == 1) {
        for (i = 0; i < 46; i++) {
            int x = (int)((h32((uint32_t)i * 31u + (uint32_t)g->frames / 2) % VIEW_W));
            int y = (int)((h32((uint32_t)i * 97u) + (uint32_t)g->frames * 5u) % VIEW_H);
            gfx_line(fb, x, y, x - 2, y + 7, RGB8(200, 224, 255));
        }
    } else if (w == 2) {
        for (i = 0; i < 40; i++) {
            int x = (int)((h32((uint32_t)i * 53u + (uint32_t)g->frames / 3) % VIEW_W));
            int y = (int)((h32((uint32_t)i * 71u) + (uint32_t)g->frames / 2) % VIEW_H);
            gfx_fill_rect(fb, x, y, 2, 2, RGB8(250, 252, 255));
        }
    } else if (w == 0 && season == SEASON_SPRING) {
        for (i = 0; i < 10; i++) {
            int x = (int)((h32((uint32_t)i * 41u + (uint32_t)g->frames / 4) % VIEW_W));
            int y = (int)((h32((uint32_t)i * 67u) + (uint32_t)g->frames) % VIEW_H);
            gfx_fill_rect(fb, x, y, 2, 1, RGB8(255, 190, 214));
        }
    } else if (w == 0 && season == SEASON_AUTUMN) {
        for (i = 0; i < 10; i++) {
            int x = (int)((h32((uint32_t)i * 43u + (uint32_t)g->frames / 4) % VIEW_W));
            int y = (int)((h32((uint32_t)i * 61u) + (uint32_t)g->frames) % VIEW_H);
            gfx_fill_rect(fb, x, y, 3, 2, RGB8(230, 130, 60));
        }
    }
    (void)phase;
}

static void pf_pill(uint16_t *fb, int x, int y, int w, int h, uint16_t fill, uint16_t border)
{
    int r = h / 2 > 6 ? 6 : h / 2;
    gfx_fill_round_rect(fb, x, y, w, h, r, border);
    gfx_fill_round_rect(fb, x + 1, y + 1, w - 2, h - 2, r > 1 ? r - 1 : 1, fill);
}

static void render_world_overlays(uint16_t *fb, const Game *g, int phase, int prompt)
{
    char buf[128], lines[4][72];
    int w, i, nl;
    /* left pill: town/zone · time (never repeats the zone name) */
    if (g->zone == ZONE_VILLAGE) {
        str_copy(buf, g->town_name[0] ? g->town_name : "피클의 숲");
        str_cat(buf, " · 본 마을");
    } else if (g->zone == ZONE_MAIN) str_copy(buf, "상점가");
    else str_copy(buf, "420 열대섬");
    str_cat(buf, " · ");
    str_cat(buf, time_name(phase));
    w = gfx_text_width(buf, 1) + 14;
    if (w > 170) w = 170;
    pf_pill(fb, 4, 4, w, 16, RGB8(20, 30, 54), COL_BORDER);
    gfx_text(fb, 11, 8, buf, COL_TEXT, 1);

    /* right pill: stars + coins */
    str_copy(buf, "★");
    str_cat_int(buf, stars_of(g));
    str_cat(buf, " · ");
    str_cat_int(buf, (int)g->coins);
    str_cat(buf, "코인");
    w = gfx_text_width(buf, 1) + 12;
    pf_pill(fb, VIEW_W - 4 - w, 4, w, 16, RGB8(20, 30, 54), COL_GOLD);
    gfx_text(fb, VIEW_W - 4 - w + 6, 8, buf, COL_TEXT, 1);

    /* second row pill: ordinance & season/weather */
    if (g->ordinance) {
        str_copy(buf, ord_names[g->ordinance]);
        w = gfx_text_width(buf, 1) + 12;
        pf_pill(fb, 4, 22, w, 14, RGB8(30, 26, 50), RGB8(255, 170, 220));
        gfx_text(fb, 10, 25, buf, RGB8(255, 224, 240), 1);
    }
    {
        int ww = weather_of(g);
        str_copy(buf, season_name(season_of(g)));
        if (ww == 1) str_cat(buf, " · 소나기");
        else if (ww == 2) str_cat(buf, " · 첫눈");
        w = gfx_text_width(buf, 1) + 12;
        pf_pill(fb, VIEW_W - 4 - w, 22, w, 14, RGB8(20, 30, 54), RGB8(140, 190, 240));
        gfx_text(fb, VIEW_W - 4 - w + 6, 25, buf, COL_TEXT, 1);
    }

    /* tour timer */
    if (g->tour_kind >= 0) {
        str_copy(buf, "투어 ");
        str_cat_int(buf, g->tour_frames / 60);
        str_cat(buf, "초 · ");
        str_cat_int(buf, g->tour_catches);
        str_cat(buf, "/2");
        w = gfx_text_width(buf, 1) + 16;
        pf_pill(fb, (VIEW_W - w) / 2, 40, w, 16, RGB8(60, 30, 20), COL_GOLD);
        gfx_text(fb, (VIEW_W - w) / 2 + 8, 44, buf, COL_GOLD, 1);
    }

    /* action prompt (the GX 3D path projects + draws its own bubble) */
    if (prompt && g->state == ST_PLAY && g->bot_mode == BOT_HUD && !g->dlg.active && !g->cs.active && g->act_kind != ACT_NONE) {
        int sx, by, sc, z;
        z = rl_project(g->cam_x_q8, g->py, g->act_wx, g->act_wy, &sx, &by, &sc);
        if (z > 0) {
            int bounce = ((g->frames / 10) & 1) ? 2 : 0;
            int bx = sx - 8, byy = by - 34 - bounce;
            if (bx < 2) bx = 2;
            if (bx > VIEW_W - 18) bx = VIEW_W - 18;
            if (byy < 2) byy = 2;
            gfx_fill_round_rect(fb, bx, byy, 16, 15, 5, COL_GOLD);
            gfx_fill_round_rect(fb, bx + 1, byy + 1, 14, 13, 4, RGB8(40, 50, 80));
            gfx_text_center(fb, bx + 8, byy + 3, "A", COL_GOLD, 1);
            gfx_fill_tri(fb, bx + 5, byy + 15, bx + 11, byy + 15, bx + 8, byy + 19, COL_GOLD);
        }
    }

    /* move-in announcement card */
    if (g->movein_show_frames > 0 && g->movein_show_cons >= 0 && g->movein_show_cons < CONS_TOTAL) {
        int c = g->movein_show_cons;
        uint16_t cc = RGB8(cons_rgb[c][0], cons_rgb[c][1], cons_rgb[c][2]);
        int byy = 56 - ((g->movein_show_frames > 190) ? (g->movein_show_frames - 190) : 0);
        gfx_fill_round_rect(fb, 34, byy, 188, 44, 8, COL_GOLD);
        gfx_fill_round_rect(fb, 35, byy + 1, 186, 42, 7, RGB8(24, 34, 62));
        gfx_fill_circle(fb, 56, byy + 22, 15, cc);
        gfx_jamo_big(fb, 48, byy + 13, c, 1, RGB8(60, 40, 60), RGB8(255, 255, 255));
        gfx_text(fb, 78, byy + 6, "이사 왔어요!", COL_GOLD, 1);
        str_copy(buf, cons_name[c]);
        str_cat(buf, " · ");
        str_cat(buf, cons_role[c]);
        gfx_text(fb, 78, byy + 21, buf, COL_TEXT, 1);
    }

    /* chapter banner */
    if (g->chapter_banner_frames > 0) {
        int sc = gfx_text_width(g->chapter_banner, 2) <= 236 ? 2 : 1;
        int bh = sc == 2 ? 34 : 24;
        int bw = gfx_text_width(g->chapter_banner, sc) + 26;
        int bx, byy;
        if (bw > 252) bw = 252;
        bx = (VIEW_W - bw) / 2;
        byy = 96 - ((g->chapter_banner_frames > 190) ? (g->chapter_banner_frames - 190) * 2 : 0);
        gfx_fill_round_rect(fb, bx, byy, bw, bh, 7, COL_GOLD);
        gfx_fill_round_rect(fb, bx + 1, byy + 1, bw - 2, bh - 2, 6, RGB8(24, 34, 62));
        gfx_text_center(fb, VIEW_W / 2, byy + (bh - (sc == 2 ? 14 : 10)) / 2, g->chapter_banner, COL_GOLD, sc);
    }

    /* toast */
    if (g->toast_frames > 0 && g->toast[0]) {
        int ty;
        nl = game_text_wrap(g->toast, 236, lines, 2);
        if (nl > 2) nl = 2;
        if (nl <= 0) nl = 1;
        ty = VIEW_H - nl * 12 - 12;
        gfx_fill_round_rect(fb, 6, ty, VIEW_W - 12, nl * 12 + 8, 6, RGB8(70, 110, 160));
        gfx_fill_round_rect(fb, 7, ty + 1, VIEW_W - 14, nl * 12 + 6, 5, RGB8(18, 26, 46));
        for (i = 0; i < nl; i++) gfx_text_center(fb, VIEW_W / 2, ty + 5 + i * 12 - 2, lines[i], COL_TEXT, 1);
    }
}

/* 행복을 가꾸는 촌장 (branch 0): warm golden pollen / fireflies drifting over the sky.
 * Screen-space sparkles, shared by the 2D renderer and the GX 3D HUD overlay. */
static void draw_golden_pollen(uint16_t *fb, const Game *g)
{
    int i;
    for (i = 0; i < 16; i++) {
        uint32_t h = h32((uint32_t)(i * 733 + 29 + g->zone * 101));
        int bx = 14 + (int)(h % 228);
        int by = 44 + (int)((h >> 8) % 120);
        int ph = g->frames + i * 41;
        int x = bx + ((ph / 22 + i * 5) % 14) - 7;
        int y = by + ((ph / 30 + i * 7) % 10) - 5 - ((ph / 140 + i) % 5);
        int tw = (ph / 9 + i) % 8;
        uint16_t col = (tw < 4) ? RGB8(255, 238, 150) : RGB8(255, 206, 104);
        if (i & 1) gfx_star4(fb, x, y, 2, col);
        else {
            gfx_fill_circle(fb, x, y, 1, col);
            if (tw < 3) gfx_pixel(fb, x + 1, y - 1, RGB8(255, 248, 210));
        }
    }
}

/* post-game rewards from the CS11 choice are drawn in the world itself */
static void draw_postgame_fx(uint16_t *fb, const Game *g, int phase)
{
    int i;
    if (!(g->flags & F_BELL_DONE)) return;
    if (g->cs_branch == 0) {
        draw_golden_pollen(fb, g);
    } else {
        /* 수평선의 등대지기: starlight reflections on the sea horizon + boosted lighthouse beam */
        if (phase == TIME_NIGHT || phase == TIME_SUNSET) {
            for (i = 0; i < 12; i++) {
                uint32_t h = h32((uint32_t)(i * 271 + 7));
                int dx = 8 + (int)(h % 208) + (int)((g->frames / 6 + i * 5) % 12);
                int dy = 92 + (int)((h >> 8) % 3) * 5 + ((i & 1) ? 2 : 0);
                int len = 2 + (int)((h >> 12) % 4);
                int tw = (g->frames / 5 + i) % 8;
                if (tw < 5) gfx_hline(fb, dx, dx + len, dy, tw < 2 ? RGB8(255, 250, 230) : RGB8(180, 220, 255));
            }
        }
        if (g->zone == ZONE_VILLAGE && pwp_is_built(g, PWP_LIGHTHOUSE)) {
            int sx, by, sc, z, k2;
            z = rl_project(g->cam_x_q8, g->py, 24 * 16 + 8, 17 * 16 + 14, &sx, &by, &sc);
            if (z > 0) {
                int ly = by - ((46 * sc) >> 8);
                int ang = (g->frames * 2) & 255, dir = ang < 128 ? 1 : -1, span = (ang & 127) * 2;
                int lean = 30 - (span * 30) / 254;
                for (k2 = -4; k2 <= 4; k2++)
                    gfx_line(fb, sx, ly, sx + dir * (104 + (k2 & 1) * 10), ly - lean + k2 * 5,
                             k2 == 0 ? RGB8(255, 250, 210) : RGB8(255, 232, 150));
                gfx_circle(fb, sx, ly, 12 + ((g->frames >> 3) & 3), RGB8(255, 238, 170));
                gfx_circle(fb, sx, ly, 20 + ((g->frames >> 4) & 3), RGB8(230, 196, 110));
            }
        }
    }
}

void render_world_top(const Game *g, uint16_t *fb)
{
    int phase = day_phase(g->day_time);
    render_ensure_init();
    if (tex_season != season_of(g)) build_textures(season_of(g));
    if (km_zone != g->zone || km_stone != (pwp_is_built(g, PWP_STONEBRIDGE) ? 1 : 0) || km_season != season_of(g)) build_kind_map(g);
    draw_world_sky(fb, g, phase);
    rl_build_rows(g->py);
    draw_ground(fb, g);
    draw_haze(fb, g, phase);
    item_n = 0;
    if (g->zone == ZONE_ISLAND) add_island_palms(g);
    else add_ambient_trees(g, phase, season_of(g));
    add_structures(g);
    add_pwps(g);
    add_actors(g);
    draw_items(fb, g);
    draw_glows_world(fb, g, phase);
    draw_particles_world(fb, g);
    draw_weather_world(fb, g, phase);
    /* night tint */
    if (phase == TIME_NIGHT) gfx_dim_rect(fb, 0, 0, VIEW_W, VIEW_H, 5);
    else if (phase == TIME_SUNSET) gfx_dim_rect(fb, 0, 0, VIEW_W, VIEW_H, 2);
    draw_postgame_fx(fb, g, phase);
    render_world_overlays(fb, g, phase, 1);
}

/* ------------------------------------------------------------------------
 * render_world_hud: ARM9 GX 3D HUD overlay pass.
 *
 * The real Nintendo DS 3D world is drawn by the GX hardware (source/gx3d.c);
 * this pass fills a transparent RGB555A1 framebuffer (bit15 = alpha) with only
 * the crisp Korean HUD (pills, banner, toast, move-in card, weather) which is
 * then uploaded as a GL_RGBA texture and composited over the 3D scene.
 * ------------------------------------------------------------------------ */
void render_world_hud(const Game *g, uint16_t *fb)
{
    int phase = day_phase(g->day_time);
    render_ensure_init();
    gfx_clear(fb, 0);
    if (g->flags & F_BELL_DONE) {
        if (g->cs_branch == 0) draw_golden_pollen(fb, g);
    }
    draw_weather_world(fb, g, phase);
    render_world_overlays(fb, g, phase, 0);
}

/* ====================================================================== */
/*  cutscene backdrops                                                     */
/* ====================================================================== */
static void mood_sky(int light, uint16_t *a, uint16_t *b, uint16_t *c)
{
    switch (light) {
        case CL_MORNING: *a = RGB8(110, 160, 230); *b = RGB8(250, 196, 170); *c = RGB8(255, 236, 200); break;
        case CL_DUSK: *a = RGB8(60, 44, 120); *b = RGB8(226, 116, 110); *c = RGB8(255, 198, 124); break;
        case CL_NIGHT: *a = RGB8(6, 10, 36); *b = RGB8(16, 26, 72); *c = RGB8(40, 52, 112); break;
        case CL_STORM: *a = RGB8(26, 30, 44); *b = RGB8(48, 54, 74); *c = RGB8(78, 86, 106); break;
        case CL_GOLDEN: *a = RGB8(96, 60, 30); *b = RGB8(240, 176, 70); *c = RGB8(255, 236, 160); break;
        case CL_DAWN: *a = RGB8(40, 60, 120); *b = RGB8(200, 130, 140); *c = RGB8(255, 200, 150); break;
        default: *a = RGB8(84, 160, 240); *b = RGB8(150, 214, 255); *c = RGB8(214, 240, 255); break;
    }
}
static void cs_grad(uint16_t *fb, int y0, int y1, uint16_t top, uint16_t bot)
{
    int y;
    for (y = y0; y < y1; y++) {
        int t = (y1 - y0) > 1 ? ((y - y0) * 16) / (y1 - y0) : 0;
        gfx_hline(fb, 0, VIEW_W - 1, y, gfx_mix(top, bot, nl_clamp(t, 0, 16)));
    }
}
static void cs_stars(uint16_t *fb, int frames, int maxy)
{
    int i;
    for (i = 0; i < 60; i++) {
        uint32_t h = h32((uint32_t)(i * 977 + 13));
        int sx = (int)(h % VIEW_W), sy = (int)((h >> 9) % (uint32_t)maxy);
        uint16_t col = ((frames / 7 + i * 5) % 16 < 8) ? RGB8(240, 244, 255) : RGB8(150, 170, 230);
        if (i % 7 == 0) gfx_star4(fb, sx, sy, 2, col); else gfx_pixel(fb, sx, sy, col);
    }
}
static void cs_fireworks(uint16_t *fb, int frames, int seed)
{
    int k;
    for (k = 0; k < 4; k++) {
        int cyc = (frames + k * 37 + seed * 13) % 90;
        int cx = 40 + ((k * 67 + seed * 29) % 180);
        int cy = 28 + ((k * 23) % 46);
        uint16_t col = (k & 1) ? RGB8(255, 190, 90) : (k == 0 ? RGB8(255, 120, 170) : RGB8(140, 220, 255));
        int rad = cyc * 3 / 4, i;
        if (cyc > 70) continue;
        {
            /* procedural ring of sparks */
            static const int8_t rx[8] = { 100, 71, 0, -71, -100, -71, 0, 71 };
            static const int8_t ry[8] = { 0, 71, 100, 71, 0, -71, -100, -71 };
            for (i = 0; i < 8; i++) {
                int px = cx + (rx[i] * rad) / 100, py = cy + (ry[i] * rad) / 100;
                gfx_star4(fb, px, py, (cyc < 30) ? 3 : 2, col);
                if (cyc > 20) gfx_pixel(fb, cx + (rx[i] * (rad - 6)) / 100, cy + (ry[i] * (rad - 6)) / 100 + 2, col);
            }
            gfx_fill_circle(fb, cx, cy, 2, RGB8(255, 250, 230));
        }
    }
}

static void draw_cut_scene(uint16_t *fb, int scene, int light, int weather, int cam, int frames)
{
    uint16_t a, b, c;
    int i;
    mood_sky(light, &a, &b, &c);
    cs_grad(fb, 0, 130, a, b);
    cs_grad(fb, 130, VIEW_H, b, c);
    if (light == CL_NIGHT || light == CL_STORM || light == CL_GOLDEN) cs_stars(fb, frames, 110);

    switch (scene) {
        case SC_TRAIN: {
            /* night sky through big window with scrolling hills */
            gfx_fill_rect(fb, 0, 0, VIEW_W, VIEW_H, RGB8(46, 34, 40));
            gfx_fill_rect(fb, 16, 22, 224, 98, RGB8(8, 12, 40));
            gfx_gradient_rect(fb, 18, 24, 220, 94, RGB8(8, 12, 44), RGB8(46, 58, 120));
            cs_stars(fb, frames, 110);
            for (i = 0; i < 6; i++) {
                int hx = ((i * 60 - (frames / 2) + cam * 2) % 320 + 320) % 320 - 32;
                gfx_fill_circle(fb, 18 + (hx % 220), 108, 20 + (i & 1) * 8, RGB8(22, 34, 70));
            }
            gfx_fill_circle(fb, 200 - (frames / 3) % 260, 44, 10, RGB8(250, 246, 214));
            gfx_rect(fb, 16, 22, 224, 98, RGB8(120, 90, 60));
            gfx_vline(fb, 128, 22, 119, RGB8(120, 90, 60));
            /* ceiling lamps + seats */
            for (i = 0; i < 4; i++) gfx_fill_round_rect(fb, 30 + i * 54, 6, 24, 7, 3, RGB8(255, 236, 170));
            gfx_fill_rect(fb, 0, 128, VIEW_W, 64, RGB8(90, 40, 46));
            for (i = 0; i < 4; i++) gfx_fill_round_rect(fb, 8 + i * 62, 132, 50, 40, 8, RGB8(190, 70, 80));
            gfx_fill_round_rect(fb, 8, 160, VIEW_W - 16, 30, 8, RGB8(70, 30, 36));
            break;
        }
        case SC_TOWNHALL: {
            gfx_fill_rect(fb, 0, 140, VIEW_W, 52, RGB8(120, 130, 90));
            gfx_fill_rect(fb, 70, 46, 116, 96, RGB8(226, 214, 190));
            gfx_rect(fb, 70, 46, 116, 96, RGB8(110, 96, 80));
            gfx_fill_tri(fb, 58, 50, 198, 50, 128, 16, RGB8(84, 126, 180));
            gfx_fill_rect(fb, 122, 8, 12, 16, RGB8(200, 170, 90));
            gfx_fill_round_rect(fb, 112, 92, 32, 50, 4, RGB8(120, 80, 56));
            gfx_fill_rect(fb, 84, 66, 22, 24, RGB8(255, 232, 160)); gfx_fill_rect(fb, 150, 66, 22, 24, RGB8(255, 232, 160));
            gfx_fill_circle(fb, 128, 36, 9, RGB8(255, 246, 214));
            /* weeds */
            for (i = 0; i < 14; i++) gfx_fill_rect(fb, 12 + i * 18, 150 + (i & 3) * 6, 3, 8, RGB8(70, 120, 60));
            break;
        }
        case SC_PLAZA: {
            gfx_fill_rect(fb, 0, 138, VIEW_W, 54, RGB8(206, 206, 190));
            for (i = 0; i < 8; i++) gfx_hline(fb, 0, VIEW_W - 1, 140 + i * 7, RGB8(180, 180, 166));
            /* bunting */
            for (i = 0; i < 14; i++) {
                uint16_t fc = (i % 3 == 0) ? RGB8(255, 120, 150) : (i % 3 == 1 ? RGB8(255, 214, 90) : RGB8(130, 210, 255));
                gfx_fill_tri(fb, 10 + i * 18, 26, 26 + i * 18, 26, 18 + i * 18, 40, fc);
            }
            gfx_hline(fb, 8, 248, 25, RGB8(150, 120, 90));
            gfx_fill_rect(fb, 108, 88, 40, 52, RGB8(236, 226, 206)); gfx_fill_tri(fb, 100, 90, 156, 90, 128, 64, RGB8(226, 96, 86));
            gfx_fill_circle(fb, 128, 118, 12, RGB8(255, 214, 90));
            break;
        }
        case SC_MUSEUM: {
            gfx_fill_rect(fb, 0, 0, VIEW_W, VIEW_H, RGB8(70, 56, 50));
            gfx_fill_rect(fb, 10, 14, 236, 140, RGB8(238, 226, 206));
            for (i = 0; i < 4; i++) gfx_fill_rect(fb, 20 + i * 62, 20, 12, 134, RGB8(250, 246, 236));
            gfx_fill_rect(fb, 0, 154, VIEW_W, 38, RGB8(120, 90, 70));
            for (i = 0; i < 3; i++) {
                gfx_fill_rect(fb, 40 + i * 66, 92, 44, 56, RGB8(190, 220, 236));
                gfx_rect(fb, 40 + i * 66, 92, 44, 56, RGB8(120, 150, 170));
            }
            gfx_fill_rect(fb, 112, 84, 32, 66, RGB8(210, 200, 186));
            gfx_fill_rect(fb, 118, 100, 20, 24, RGB8(150, 210, 240));
            break;
        }
        case SC_RAIL: {
            gfx_fill_rect(fb, 0, 134, VIEW_W, 58, RGB8(150, 140, 120));
            for (i = 0; i < 8; i++) gfx_hline(fb, 0, VIEW_W - 1, 138 + i * 7, RGB8(120, 110, 96));
            gfx_fill_rect(fb, 0, 120, VIEW_W, 14, RGB8(120, 100, 90));
            gfx_hline(fb, 0, VIEW_W - 1, 122, RGB8(200, 200, 210)); gfx_hline(fb, 0, VIEW_W - 1, 130, RGB8(200, 200, 210));
            /* crossing X sign + signal */
            gfx_fill_rect(fb, 110, 40, 6, 84, RGB8(255, 240, 120));
            gfx_line(fb, 84, 46, 142, 86, RGB8(255, 220, 80)); gfx_line(fb, 142, 46, 84, 86, RGB8(255, 220, 80));
            gfx_line(fb, 84, 46, 142, 86, RGB8(40, 40, 40)); gfx_line(fb, 142, 46, 84, 86, RGB8(40, 40, 40));
            gfx_fill_round_rect(fb, 178, 66, 22, 44, 4, RGB8(60, 60, 70));
            gfx_fill_circle(fb, 189, 78, 6, ((frames / 10) & 1) ? RGB8(255, 60, 60) : RGB8(120, 30, 30));
            gfx_fill_circle(fb, 189, 96, 6, RGB8(255, 220, 90));
            break;
        }
        case SC_CAFE: {
            gfx_fill_rect(fb, 0, 0, VIEW_W, VIEW_H, RGB8(54, 36, 30));
            gfx_fill_rect(fb, 12, 14, 120, 96, RGB8(10, 16, 44));
            gfx_gradient_rect(fb, 12, 14, 120, 96, RGB8(10, 16, 44), RGB8(40, 50, 110));
            gfx_fill_circle(fb, 92, 44, 14, RGB8(248, 244, 214));
            cs_stars(fb, frames, 108);
            gfx_rect(fb, 12, 14, 120, 96, RGB8(120, 80, 50));
            gfx_fill_rect(fb, 0, 128, VIEW_W, 64, RGB8(96, 62, 44));
            gfx_fill_rect(fb, 0, 118, VIEW_W, 14, RGB8(140, 96, 64));
            for (i = 0; i < 3; i++) {
                gfx_vline(fb, 44 + i * 84, 0, 22, RGB8(60, 44, 36));
                gfx_fill_circle(fb, 44 + i * 84, 30, 10, RGB8(255, 226, 140));
            }
            break;
        }
        case SC_BRIDGE: {
            gfx_fill_rect(fb, 0, 120, VIEW_W, 30, RGB8(72, 150, 230));
            for (i = 0; i < 6; i++) gfx_hline(fb, 20 + i * 12, 120 + i * 14, 130 + i * 3, RGB8(150, 210, 250));
            gfx_fill_rect(fb, 0, 148, VIEW_W, 44, RGB8(96, 150, 84));
            /* stone arch bridge */
            gfx_fill_circle(fb, 128, 152, 62, RGB8(120, 170, 230));
            gfx_fill_rect(fb, 0, 140, VIEW_W, 8, RGB8(206, 200, 186));
            for (i = 0; i < 13; i++) gfx_fill_rect(fb, 6 + i * 20, 126, 6, 16, RGB8(190, 186, 174));
            gfx_fill_circle(fb, 128, 152, 52, RGB8(72, 150, 230));
            gfx_fill_rect(fb, 0, 150, VIEW_W, 42, RGB8(206, 200, 186));
            gfx_fill_circle(fb, 128, 152, 48, RGB8(72, 150, 230));
            gfx_fill_circle(fb, 128, 156, 40, RGB8(96, 58, 44));
            break;
        }
        case SC_CAMP: {
            gfx_fill_rect(fb, 0, 132, VIEW_W, 60, RGB8(36, 52, 44));
            for (i = 0; i < 7; i++) {
                int tx = i * 44 - 10;
                gfx_fill_rect(fb, tx + 16, 86, 8, 48, RGB8(50, 36, 30));
                gfx_fill_circle(fb, tx + 20, 74, 22, RGB8(20, 44, 40));
            }
            gfx_fill_tri(fb, 44, 150, 120, 150, 82, 104, RGB8(220, 130, 60));
            gfx_fill_tri(fb, 66, 150, 98, 150, 82, 130, RGB8(60, 40, 30));
            gfx_fill_circle(fb, 162, 144, 14, RGB8(255, 140, 50));
            gfx_fill_circle(fb, 162, 140, 9, RGB8(255, 210, 90));
            gfx_fill_circle(fb, 162, 136, 4, RGB8(255, 246, 190));
            for (i = 0; i < 6; i++) gfx_fill_rect(fb, 144 + i * 7, 154, 5, 5, RGB8(110, 84, 60));
            break;
        }
        case SC_SEA: case SC_ISLAND_SHORE: {
            gfx_fill_rect(fb, 0, 108, VIEW_W, 84, RGB8(16, 36, 84));
            for (i = 0; i < 10; i++) {
                int wy = 114 + i * 8;
                int off = (frames / 3 + i * 13) % 40;
                gfx_hline(fb, 20 + off, 90 + off, wy, RGB8(60, 96, 170));
                gfx_hline(fb, 130 + off, 230 + off, wy + 2, RGB8(84, 120, 196));
            }
            /* moon & reflection */
            gfx_fill_circle(fb, 190, 46, 22, RGB8(250, 244, 206));
            gfx_fill_circle(fb, 182, 40, 5, RGB8(224, 216, 184)); gfx_fill_circle(fb, 196, 52, 4, RGB8(224, 216, 184));
            for (i = 0; i < 9; i++) gfx_hline(fb, 172 + (i & 1) * 4, 208 - (i & 1) * 4, 76 + i * 9, RGB8(240, 230, 170));
            if (scene == SC_SEA) {
                /* boat silhouette + lantern */
                gfx_fill_tri(fb, 92, 156, 168, 156, 130, 148, RGB8(60, 44, 34));
                gfx_fill_rect(fb, 88, 156, 84, 8, RGB8(60, 44, 34));
                gfx_vline(fb, 170, 116, 156, RGB8(90, 70, 50));
                gfx_fill_circle(fb, 172, 116, 5, RGB8(255, 220, 120));
            } else {
                gfx_fill_rect(fb, 0, 150, VIEW_W, 42, RGB8(236, 218, 160));
                for (i = 0; i < 4; i++) {
                    int px = 30 + i * 62;
                    gfx_fill_rect(fb, px, 96, 4, 56, RGB8(120, 84, 56));
                    gfx_fill_circle(fb, px + 2, 88, 18, RGB8(24, 70, 50));
                }
            }
            break;
        }
        case SC_MUSEUM_RELIC: {
            gfx_fill_rect(fb, 0, 0, VIEW_W, VIEW_H, RGB8(40, 30, 46));
            gfx_gradient_rect(fb, 24, 30, 208, 120, RGB8(60, 44, 86), RGB8(120, 84, 120));
            gfx_fill_rect(fb, 0, 150, VIEW_W, 42, RGB8(70, 50, 60));
            gfx_fill_rect(fb, 104, 118, 48, 40, RGB8(200, 180, 140));
            gfx_fill_ellipse(fb, 128, 118, 24, 6, RGB8(230, 210, 170));
            /* four floating relics */
            gfx_fill_circle(fb, 86, 86, 10, RGB8(255, 236, 150)); gfx_fill_circle(fb, 170, 86, 10, RGB8(150, 220, 255));
            gfx_fill_circle(fb, 128, 60, 10, RGB8(255, 190, 220)); gfx_fill_circle(fb, 128, 106, 10, RGB8(180, 255, 190));
            gfx_circle(fb, 128, 84, 34 + ((frames >> 3) & 3), RGB8(255, 232, 150));
            gfx_jamo_big(fb, 112, 68, CONS_SSANG, 3, RGB8(255, 224, 120), RGB8(90, 60, 30));
            break;
        }
        case SC_BELLTOWER: {
            gfx_fill_rect(fb, 0, 140, VIEW_W, 52, RGB8(70, 84, 60));
            /* tower silhouette */
            gfx_fill_rect(fb, 112, 54, 32, 90, RGB8(120, 100, 70));
            gfx_fill_rect(fb, 104, 48, 48, 10, RGB8(90, 74, 54));
            gfx_fill_tri(fb, 100, 50, 156, 50, 128, 18, RGB8(90, 74, 54));
            gfx_fill_rect(fb, 118, 70, 20, 24, RGB8(40, 30, 24));
            if (light == CL_GOLDEN) {
                gfx_fill_circle(fb, 128, 82, 10, RGB8(255, 224, 100));
                gfx_circle(fb, 128, 82, 20 + ((frames >> 3) & 3), RGB8(255, 236, 150));
            } else {
                gfx_fill_circle(fb, 128, 84, 7, RGB8(160, 140, 90));
            }
            if (light == CL_STORM) {
                for (i = 0; i < 5; i++) gfx_fill_circle(fb, 30 + i * 52, 30 + (i & 1) * 10, 24, RGB8(56, 60, 78));
                if ((frames / 9) % 7 == 0) gfx_fill_rect(fb, 0, 0, VIEW_W, VIEW_H, RGB8(230, 236, 255));
            }
            break;
        }
        case SC_LIGHTHOUSE: {
            gfx_fill_rect(fb, 0, 120, VIEW_W, 72, RGB8(14, 30, 74));
            for (i = 0; i < 8; i++) gfx_hline(fb, (i * 37 + frames / 4) % 160, (i * 37 + frames / 4) % 160 + 70, 126 + i * 8, RGB8(50, 80, 150));
            gfx_fill_rect(fb, 40, 150, 176, 42, RGB8(52, 70, 60));
            /* lighthouse */
            for (i = 0; i < 74; i++) {
                int wd = 16 + i / 6;
                gfx_fill_rect(fb, 128 - wd / 2, 76 + i, wd, 1, ((i / 10) & 1) ? RGB8(230, 80, 80) : RGB8(250, 246, 236));
            }
            gfx_fill_rect(fb, 114, 66, 28, 12, RGB8(70, 80, 100));
            gfx_fill_circle(fb, 128, 72, 8, RGB8(255, 246, 180));
            gfx_fill_tri(fb, 112, 66, 144, 66, 128, 50, RGB8(230, 80, 80));
            {
                int ang = (frames * 3) & 255, dir = ang < 128 ? 1 : -1, span = (ang & 127) * 2;
                int lean = 44 - (span * 44) / 254;
                for (i = -2; i <= 2; i++) gfx_line(fb, 128, 72, 128 + dir * (80 + i * 8), 72 - lean + i * 6, RGB8(255, 238, 160));
            }
            break;
        }
        default: { /* SC_FESTIVAL / SC_STORM */
            if (scene == SC_STORM) {
                for (i = 0; i < 6; i++) gfx_fill_circle(fb, 20 + i * 46, 34 + (i & 1) * 12, 26, RGB8(50, 54, 72));
                if ((frames / 8) % 9 == 0) gfx_fill_rect(fb, 0, 0, VIEW_W, VIEW_H, RGB8(230, 236, 255));
                gfx_fill_rect(fb, 0, 146, VIEW_W, 46, RGB8(60, 72, 60));
            } else {
                cs_fireworks(fb, frames, 3);
                gfx_fill_rect(fb, 0, 144, VIEW_W, 48, RGB8(30, 44, 40));
                for (i = 0; i < 5; i++) {
                    gfx_fill_tri(fb, 20 + i * 50, 150, 62 + i * 50, 150, 41 + i * 50, 132,
                                 (i & 1) ? RGB8(255, 140, 180) : RGB8(255, 214, 90));
                }
                for (i = 0; i < 12; i++) gfx_fill_circle(fb, 14 + i * 21, 160 + (i & 1) * 8, 2, RGB8(255, 236, 150));
            }
            break;
        }
    }

    /* weather overlays */
    if (weather == CW_RAIN) {
        for (i = 0; i < 50; i++) {
            int x = (int)(h32((uint32_t)i * 31u + (uint32_t)frames / 2) % VIEW_W);
            int y = (int)((h32((uint32_t)i * 97u) + (uint32_t)frames * 6u) % VIEW_H);
            gfx_line(fb, x, y, x - 3, y + 9, RGB8(200, 224, 255));
        }
    } else if (weather == CW_SNOW) {
        for (i = 0; i < 40; i++) {
            int x = (int)(h32((uint32_t)i * 53u + (uint32_t)frames / 3) % VIEW_W);
            int y = (int)((h32((uint32_t)i * 71u) + (uint32_t)frames / 2) % VIEW_H);
            gfx_fill_rect(fb, x, y, 2, 2, RGB8(250, 252, 255));
        }
    } else if (weather == CW_PETALS) {
        for (i = 0; i < 14; i++) {
            int x = (int)((h32((uint32_t)i * 41u + (uint32_t)frames / 4) % VIEW_W));
            int y = (int)((h32((uint32_t)i * 67u) + (uint32_t)frames) % VIEW_H);
            gfx_fill_rect(fb, x, y, 2, 1, RGB8(255, 190, 214));
        }
    } else if (weather == CW_LEAVES) {
        for (i = 0; i < 14; i++) {
            int x = (int)((h32((uint32_t)i * 43u + (uint32_t)frames / 4) % VIEW_W));
            int y = (int)((h32((uint32_t)i * 61u) + (uint32_t)frames) % VIEW_H);
            gfx_fill_rect(fb, x, y, 3, 2, RGB8(230, 140, 60));
        }
    } else if (weather == CW_FIREFLIES) {
        for (i = 0; i < 16; i++) {
            int x = (int)((h32((uint32_t)i * 47u) % 230) + 12 + ((frames / 9 + i) % 9) - 4);
            int y = 90 + (int)(h32((uint32_t)i * 23u + 5u) % 80);
            if (((frames / 7 + i) % 6) < 4) gfx_fill_circle(fb, x, y, 1, RGB8(230, 250, 150));
        }
    } else if (weather == CW_SPARKLE) {
        for (i = 0; i < 18; i++) {
            int x = (int)(h32((uint32_t)i * 59u + (uint32_t)frames / 5) % VIEW_W);
            int y = (int)(h32((uint32_t)i * 83u) % VIEW_H);
            gfx_star4(fb, x, y, (i & 1) ? 2 : 1, RGB8(255, 240, 180));
        }
    } else if (weather == CW_FIREWORKS) {
        cs_fireworks(fb, frames, 7);
    }
}

static void blit_pickle_fb(uint16_t *fb, int cons, int expr, int cx, int by, int scale_q8, int highlight)
{
    const Sprite *s = &s_pickle[nl_clamp(cons, 0, CONS_TOTAL - 1)][nl_clamp(expr, 0, 3)];
    if (highlight) {
        int w = (s->w * scale_q8) >> 8;
        gfx_fill_ellipse(fb, cx, by - 2, w / 2 + 3, 4, RGB8(255, 236, 170));
    }
    {
        int dw = (s->w * scale_q8) >> 8, dh = (s->h * scale_q8) >> 8, dy, dx;
        int x0 = cx - dw / 2, y0 = by - dh;
        for (dy = 0; dy < dh; dy++) {
            int py = y0 + dy, sy;
            const uint16_t *row;
            if (py < 0 || py >= VIEW_H) continue;
            sy = (dy * s->h) / dh;
            if (sy >= s->h) sy = s->h - 1;
            row = s->px + sy * s->w;
            for (dx = 0; dx < dw; dx++) {
                int sx = (dx * s->w) / dw;
                uint16_t c;
                if (sx >= s->w) sx = s->w - 1;
                c = row[sx];
                if (!c) continue;
                if ((unsigned)(x0 + dx) < VIEW_W) fb[py * VIEW_W + x0 + dx] = c;
            }
        }
    }
}

void render_cutscene_top(const Game *g, uint16_t *fb)
{
    const Cutscene *cs = &g->cs;
    int i, sx = 0, sy = 0;
    render_ensure_init();
    if (cs->shake > 0) { sx = (cs->frames & 1) ? 2 : -2; sy = (cs->frames & 2) ? 2 : -2; }
    draw_cut_scene(fb, cs->scene, cs->light, cs->weather, cs->cam_x, cs->frames);
    /* actors */
    for (i = 0; i < cs->actor_n; i++) {
        int by, bx, ex;
        if (!cs->actor_vis[i]) continue;
        bx = cs->actor_x[i];
        by = 168 + (((cs->frames / 18 + i) & 1) ? 1 : 0);
        ex = (cs->speaker == cs->actor_cons[i] && cs->wait_input) ? cs->expr : cs->actor_expr[i];
        blit_pickle_fb(fb, cs->actor_cons[i], ex, bx, by, 384, cs->speaker == cs->actor_cons[i] && cs->wait_input);
    }
    /* narrator soft spotlight none */
    /* letterbox bars */
    if (cs->bar_h > 0) {
        gfx_fill_rect(fb, 0, 0, VIEW_W, cs->bar_h, RGB8(6, 8, 14));
        gfx_fill_rect(fb, 0, VIEW_H - cs->bar_h, VIEW_W, cs->bar_h, RGB8(6, 8, 14));
    }
    /* small scene title on the top bar */
    if (cs->bar_h >= 16) gfx_text(fb, 8, 4, cutscene_title(cs->id), RGB8(200, 210, 230), 1);
    /* fade overlay */
    if (cs->fade > 0) gfx_dim_rect(fb, 0, 0, VIEW_W, VIEW_H, cs->fade > 16 ? 16 : cs->fade);
    if (cs->flash > 0) {
        int t = cs->flash;
        if (t > 16) t = 16;
        gfx_dim_rect(fb, 0, 0, VIEW_W, VIEW_H, 0);
        for (i = 0; i < 8; i++) gfx_pixel_mix(fb, i, i, RGB8(255, 250, 230), t);
    }
    /* shake: tiny border offset illusion */
    if (sx || sy) {
        gfx_hline(fb, 0, VIEW_W - 1, 0, RGB8(10, 12, 20));
        gfx_vline(fb, 0, 0, VIEW_H - 1, RGB8(10, 12, 20));
    }
}

void render_credits_top(const Game *g, uint16_t *fb)
{
    int i;
    render_ensure_init();
    if (!spr_ready) return;
    cs_grad(fb, 0, 130, RGB8(6, 10, 36), RGB8(18, 28, 74));
    cs_grad(fb, 130, VIEW_H, RGB8(18, 28, 74), RGB8(44, 54, 112));
    cs_stars(fb, g->credits_timer, 110);
    cs_fireworks(fb, g->credits_timer, 11);
    gfx_fill_rect(fb, 0, 146, VIEW_W, 46, RGB8(30, 44, 40));
    for (i = 0; i < 8; i++) {
        int c = i * 2;
        blit_pickle_fb(fb, c % CONS_TOTAL, 1, 20 + i * 31, 172 - ((i & 1) * 4), 300, 0);
    }
    gfx_text_center_shadow(fb, 128, 10, "튀어나와요 피클의 숲 DS", COL_GOLD, RGB8(40, 30, 20), 1);
}

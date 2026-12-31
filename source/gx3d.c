/*
 * gx3d.c - REAL Nintendo DS ARM9 GX hardware 3D renderer for
 *          튀어나와요 피클의 숲 DS+ (PICKLE FOREST: NEW LEAF DS+ v1.1.0)
 *
 * Replaces the top-screen software world view on real DS hardware with the
 * GX 3D geometry engine:
 *   - curved rolling-log ground mesh (vertex y -= k * dz^2, Gouraud colors)
 *   - real 3D buildings (walls, sloped gable/pediment roofs, clock tower,
 *     door/window quads glowing at night), PWP projects (rotating 3D 420
 *     lighthouse with a translucent light cone, golden bell tower, fountain,
 *     camp fire...), 3D trees / palm trees / forest wall, flowers
 *   - extruded consonant pickle villagers (textured 10x10 Johab jamo masks
 *     with a dark 3D back slab) and a real 3D yellow-hat player character
 *   - hardware Z-buffer, directional GX lighting (glLight + glNormal +
 *     glMaterialf), hardware fog (glFogDensity / glFogOffset) fading into
 *     the time-of-day sky, smooth camera follow
 *   - the crisp Korean HUD (render_world_hud) is uploaded as a 256x256
 *     GL_RGBA texture and drawn as a screen-space quad on top (bit15 of the
 *     RGB555A1 framebuffer is the texture alpha bit).
 *
 * Only compiled for ARM9 (devkitARM); the host preview/CI build keeps the
 * portable C99 software renderer in render.c.
 */
#ifdef ARM9

#include <nds.h>
#include <stdint.h>
#include <string.h>

#include "game.h"
#include "gx3d.h"
#include "font_kr.h"

/* ------------------------------------------------------------- units ---- */
#define PXQ 128   /* 1 world pixel (1/32 unit) in Q12 */
#define TQ  2048  /* 1 map tile (16 px = 0.5 unit)   */

/* ------------------------------------------------------------ camera ---- */
#define CAM_DIST   11059   /* 2.70 units behind camera focus */
#define CAM_HEIGHT  7373   /* 1.80 units high            */
#define CAM_TY      1843   /* 0.45 look-at height        */
#define CAM_TDZ    (-1434) /* -0.35 look-at z offset     */
#define CAM_FAR    32358   /* 7.90 far plane             */
#define FOVY_UNITS 6007    /* 66 deg * 32768 / 360       */
#define ASPECT_F32 5461    /* 256/192 in 20.12 fixed     */
#define NEAR_F32   410
#define CLIP_FAR   32358

/* integer projection constants (must match the look-at above) for the HUD "A" bubble */
#define PK_FY   (-1658)
#define PK_FZ   (-3745)
#define PK_UPY   3745
#define PK_UPZ  (-1658)
#define PK_KY    6307
#define PK_KX    4730

/* ------------------------------------------------------ rolling log ----- */
#define BEND_D0  4096   /* 1.0 unit ahead of the camera: still flat */
#define BEND_K   143    /* 0.035 (Q12) curvature per unit^2        */

/* --------------------------------------------------------------- fog ---- */
#define FOG_SHIFT 4
#define FOG_OFF   0x7AC5

#define SHADOW_MAX 72
#define GLOW_MAX   14
#define ACTOR_MAX  20

static int cam_x_q, cam_z_q, camz_q;
static int last_zone = -1, cam_init = 0;

static int TL_R = 256, TL_G = 256, TL_B = 256;
static int S_TOP[3] = { 86, 166, 240 };
static int S_HOR[3] = { 200, 230, 250 };
static int S_HOR5[3] = { 25, 28, 31 };

static int tex_id = -1;
static u16 *tex_vram = 0;
static u16 hud_buf[256 * 256] __attribute__((aligned(32)));
static int gx_ready = 0;

static int sh_x[SHADOW_MAX], sh_z[SHADOW_MAX], sh_r[SHADOW_MAX], sh_n;
static int glw_x[GLOW_MAX][4], glw_y[GLOW_MAX][4], glw_z[GLOW_MAX][4];
static rgb glw_c[GLOW_MAX];
static int glw_n;
static int actor_c[ACTOR_MAX], actor_x[ACTOR_MAX], actor_z[ACTOR_MAX], actor_bob[ACTOR_MAX];
static int actor_n;

/* ====================================================================== */
/*  small color / vertex helpers                                           */
/* ====================================================================== */
static int tq(int v, int tl)
{
    int x = (v * tl) >> 8;
    if (x < 0) x = 0;
    if (x > 255) x = 255;
    return x;
}
static int c5(int v255, int pct32)
{
    int x = (v255 * pct32) >> 5;
    if (x > 255) x = 255;
    return (x * 31 + 127) / 255;
}
static int clamp255(int v) { return v < 0 ? 0 : (v > 255 ? 255 : v); }

/* tinted color (time of day) for unlit polygons */
static rgb tcol(int r, int g, int b)
{
    return RGB15(tq(r, TL_R) >> 3, tq(g, TL_G) >> 3, tq(b, TL_B) >> 3);
}
/* raw (untinted) color for glows and night windows */
static rgb ncol(int r, int g, int b)
{
    return RGB15(clamp255(r) >> 3, clamp255(g) >> 3, clamp255(b) >> 3);
}

/* lit material: ambient 13/32 + diffuse 23/32 (max brightness ~0.94) */
static void lit(int r, int g, int b)
{
    int rr = tq(r, TL_R), gg = tq(g, TL_G), bb = tq(b, TL_B);
    glMaterialf(GL_DIFFUSE, RGB15(c5(rr, 23), c5(gg, 23), c5(bb, 23)));
    glMaterialf(GL_AMBIENT, RGB15(c5(rr, 13), c5(gg, 13), c5(bb, 13)));
}

static void vv(int x, int y, int z)
{
    glVertex3v16((v16)x, (v16)y, (v16)z);
}

#define NRM(x, y, z) ((u32)((floattov10(x) & 0x3FF) | ((floattov10(y) & 0x3FF) << 10) | ((floattov10(z) & 0x3FF) << 20)))

/* unlit axis-aligned quad in a z plane (front-facing +z), tinted */
static void front_quad(int x0, int x1, int y0, int y1, int z, int r, int g, int b)
{
    glColor(tcol(r, g, b));
    vv(x0, y0, z); vv(x1, y0, z); vv(x1, y1, z); vv(x0, y1, z);
}
/* emissive (untinted) quad in a z plane */
static void quad_emis(int r, int g, int b, int x0, int x1, int y0, int y1, int z)
{
    glColor(ncol(r, g, b));
    vv(x0, y0, z); vv(x1, y0, z); vv(x1, y1, z); vv(x0, y1, z);
}
/* axis-aligned lit box: front, back, left, right, top faces */
static void box_lit(int x0, int y0, int z0, int x1, int y1, int z1, int r, int g, int b)
{
    lit(r, g, b);
    glNormal(NRM(0, 0, 1));
    vv(x0, y0, z1); vv(x1, y0, z1); vv(x1, y1, z1); vv(x0, y1, z1);
    glNormal(NRM(0, 0, -1));
    vv(x1, y0, z0); vv(x0, y0, z0); vv(x0, y1, z0); vv(x1, y1, z0);
    glNormal(NRM(-1, 0, 0));
    vv(x0, y0, z0); vv(x0, y0, z1); vv(x0, y1, z1); vv(x0, y1, z0);
    glNormal(NRM(1, 0, 0));
    vv(x1, y0, z1); vv(x1, y0, z0); vv(x1, y1, z0); vv(x1, y1, z1);
    glNormal(NRM(0, 1, 0));
    vv(x0, y1, z1); vv(x1, y1, z1); vv(x1, y1, z0); vv(x0, y1, z0);
}

/* 4-sided pyramid (triangles emitted as degenerate quads) */
static void pyr_lit(int cx, int yb, int cz, int ya, int half, int r, int g, int b)
{
    lit(r, g, b);
    glNormal(NRM(0, 0.71f, 0.71f));
    vv(cx - half, yb, cz + half); vv(cx + half, yb, cz + half); vv(cx, ya, cz); vv(cx, ya, cz);
    glNormal(NRM(0, 0.71f, -0.71f));
    vv(cx + half, yb, cz - half); vv(cx - half, yb, cz - half); vv(cx, ya, cz); vv(cx, ya, cz);
    glNormal(NRM(0.71f, 0.71f, 0));
    vv(cx + half, yb, cz + half); vv(cx + half, yb, cz - half); vv(cx, ya, cz); vv(cx, ya, cz);
    glNormal(NRM(-0.71f, 0.71f, 0));
    vv(cx - half, yb, cz - half); vv(cx - half, yb, cz + half); vv(cx, ya, cz); vv(cx, ya, cz);
}

/* sloped gable roof (ridge along X) with overhanging eaves */
static void roof_gable(int x0, int x1, int zb, int zf, int ye, int yr, int ov,
                       int rr, int rg, int rb, int wr, int wg, int wb)
{
    int mid = (zb + zf) >> 1;
    int xa = x0 - ov, xb = x1 + ov, zf2 = zf + ov, zb2 = zb - ov;
    lit(rr, rg, rb);
    glNormal(NRM(0, 0.72f, 0.69f));
    vv(xa, ye, zf2); vv(xb, ye, zf2); vv(xb, yr, mid); vv(xa, yr, mid);
    glNormal(NRM(0, 0.72f, -0.69f));
    vv(xb, ye, zb2); vv(xa, ye, zb2); vv(xa, yr, mid); vv(xb, yr, mid);
    lit(wr, wg, wb);
    glNormal(NRM(-0.99f, 0.05f, 0));
    vv(x0, ye - 2, zf); vv(x0, ye - 2, zb); vv(x0, yr - 240, mid); vv(x0, yr - 240, mid);
    glNormal(NRM(0.99f, 0.05f, 0));
    vv(x1, ye - 2, zb); vv(x1, ye - 2, zf); vv(x1, yr - 240, mid); vv(x1, yr - 240, mid);
}

/* pediment roof (ridge along Z, big triangular front) */
static void roof_pediment(int x0, int x1, int zb, int zf, int ye, int yr, int ov,
                          int rr, int rg, int rb, int wr, int wg, int wb)
{
    int xm = (x0 + x1) >> 1;
    int xa = x0 - ov, xb = x1 + ov, zf2 = zf + ov, zb2 = zb - ov;
    lit(rr, rg, rb);
    glNormal(NRM(-0.71f, 0.70f, 0));
    vv(xa, ye, zf2); vv(xa, ye, zb2); vv(xm, yr, zb2); vv(xm, yr, zf2);
    glNormal(NRM(0.71f, 0.70f, 0));
    vv(xb, ye, zb2); vv(xb, ye, zf2); vv(xm, yr, zf2); vv(xm, yr, zb2);
    lit(wr, wg, wb);
    glNormal(NRM(0, 0.08f, 0.99f));
    vv(x0, ye, zf); vv(x1, ye, zf); vv(xm, yr - 80, zf); vv(xm, yr - 80, zf);
    glNormal(NRM(0, 0.08f, -0.99f));
    vv(x1, ye, zb); vv(x0, ye, zb); vv(xm, yr - 80, zb); vv(xm, yr - 80, zb);
}

static void add_shadow(int x, int z, int r)
{
    if (sh_n >= SHADOW_MAX) return;
    sh_x[sh_n] = x; sh_z[sh_n] = z; sh_r[sh_n] = r; sh_n++;
}
static void add_glow_quad(int x0, int y0, int z0, int x1, int y1, int z1,
                          int x2, int y2, int z2, int x3, int y3, int z3, int r, int g, int b)
{
    if (glw_n >= GLOW_MAX) return;
    glw_x[glw_n][0] = x0; glw_y[glw_n][0] = y0; glw_z[glw_n][0] = z0;
    glw_x[glw_n][1] = x1; glw_y[glw_n][1] = y1; glw_z[glw_n][1] = z1;
    glw_x[glw_n][2] = x2; glw_y[glw_n][2] = y2; glw_z[glw_n][2] = z2;
    glw_x[glw_n][3] = x3; glw_y[glw_n][3] = y3; glw_z[glw_n][3] = z3;
    glw_c[glw_n] = ncol(r, g, b);
    glw_n++;
}
/* camera-facing halo quad */
static void add_glow_bb(int x, int y, int z, int r, int cr, int cg, int cb)
{
    add_glow_quad(x - r, y - r, z, x + r, y - r, z, x + r, y + r, z, x - r, y + r, z, cr, cg, cb);
}

/* rolling-log bend: ground drops away toward the horizon */
static int bend_q(int z)
{
    int dz = camz_q + CAM_DIST - z;
    int e, sq;
    if (dz <= BEND_D0) return 0;
    e = (dz - BEND_D0) >> 6;      /* Q6 */
    sq = e * e;                   /* Q12 of squared units */
    return -((BEND_K * sq) >> 12);
}

static int visible(int x, int z, int margin)
{
    if (z > camz_q + 9000 + margin) return 0;
    if (z < camz_q - 33000 - margin) return 0;
    if (x < cam_x_q - 26000 - margin || x > cam_x_q + 26000 + margin) return 0;
    return 1;
}

/* ====================================================================== */
/*  phase / season / weather palettes                                      */
/* ====================================================================== */
static int mixi(int a, int b, int t16) { return a + ((b - a) * t16) / 16; }

static void phase_setup(int phase, int season, int weather)
{
    int tr, tg, tb, i;
    if (phase == TIME_SUNSET) {
        S_TOP[0] = 64; S_TOP[1] = 48; S_TOP[2] = 128;
        S_HOR[0] = 255; S_HOR[1] = 178; S_HOR[2] = 118;
        tr = 255; tg = 196; tb = 170;
    } else if (phase == TIME_NIGHT) {
        S_TOP[0] = 10; S_TOP[1] = 14; S_TOP[2] = 46;
        S_HOR[0] = 46; S_HOR[1] = 60; S_HOR[2] = 122;
        tr = 126; tg = 148; tb = 212;
    } else if (phase == TIME_MORNING) {
        if (season == SEASON_WINTER) { S_TOP[0] = 136; S_TOP[1] = 176; S_TOP[2] = 232; S_HOR[0] = 244; S_HOR[1] = 236; S_HOR[2] = 238; }
        else { S_TOP[0] = 104; S_TOP[1] = 152; S_TOP[2] = 226; S_HOR[0] = 255; S_HOR[1] = 224; S_HOR[2] = 186; }
        tr = 256; tg = 244; tb = 232;
    } else {
        S_TOP[0] = 86; S_TOP[1] = 166; S_TOP[2] = 240;
        S_HOR[0] = 204; S_HOR[1] = 232; S_HOR[2] = 252;
        tr = 256; tg = 256; tb = 256;
    }
    if (weather == 1) {
        S_TOP[0] = mixi(S_TOP[0], 92, 6); S_TOP[1] = mixi(S_TOP[1], 100, 6); S_TOP[2] = mixi(S_TOP[2], 120, 6);
        S_HOR[0] = mixi(S_HOR[0], 140, 6); S_HOR[1] = mixi(S_HOR[1], 150, 6); S_HOR[2] = mixi(S_HOR[2], 170, 6);
        tr = 202; tg = 208; tb = 220;
    } else if (weather == 2) {
        S_TOP[0] = mixi(S_TOP[0], 176, 6); S_TOP[1] = mixi(S_TOP[1], 186, 6); S_TOP[2] = mixi(S_TOP[2], 206, 6);
        S_HOR[0] = mixi(S_HOR[0], 226, 6); S_HOR[1] = mixi(S_HOR[1], 234, 6); S_HOR[2] = mixi(S_HOR[2], 244, 6);
        tr = 236; tg = 240; tb = 250;
    }
    TL_R = tr; TL_G = tg; TL_B = tb;
    for (i = 0; i < 3; i++) S_HOR5[i] = S_HOR[i] >> 3;
    if (S_HOR5[0] > 31) S_HOR5[0] = 31;
    if (S_HOR5[1] > 31) S_HOR5[1] = 31;
    if (S_HOR5[2] > 31) S_HOR5[2] = 31;
}

/* ====================================================================== */
/*  ground: run-length rolling-log mesh with per-vertex Gouraud colors     */
/* ====================================================================== */
static int kind_at(const Game *g, int tx, int ty)
{
    int w = zone_w(g->zone), h = zone_h(g->zone);
    uint8_t k;
    if (tx < 0 || ty < 0 || tx >= w || ty >= h) return (g->zone == ZONE_ISLAND) ? T_WATER : T_GRASS;
    k = (uint8_t)map_tile_kind(g, g->zone, tx, ty);
    if (map_char(g, g->zone, tx, ty) == 'B') k = pwp_is_built(g, PWP_STONEBRIDGE) ? T_STONE : T_WATER;
    return k;
}

static uint32_t gh(uint32_t a, uint32_t b)
{
    uint32_t v = a * 733u + b * 1513u + 17u;
    v ^= v >> 7; v *= 0x9E3779B1u; v ^= v >> 13;
    return v;
}

static rgb ground_col(int kind, int tx, int ty, int season, int frames, int zone, int corner, int foam)
{
    int r, g, b, f;
    uint32_t h = gh((uint32_t)(tx * 4 + corner), (uint32_t)(ty * 7 + 3));
    int d = (int)(h & 31u);
    switch (kind) {
        case T_TREE: case T_HOUSE: {
            static const int gc[4][2][3] = {
                { { 96, 190, 92 }, { 82, 170, 82 } },
                { { 74, 166, 82 }, { 60, 142, 68 } },
                { { 192, 146, 68 }, { 164, 116, 50 } },
                { { 214, 226, 240 }, { 186, 202, 224 } }
            };
            r = gc[season][1][0]; g = gc[season][1][1]; b = gc[season][1][2];
            break; }
        case T_MEADOW: {
            static const int gm[4][2][3] = {
                { { 112, 210, 104 }, { 96, 190, 96 } },
                { { 88, 184, 92 }, { 70, 160, 78 } },
                { { 208, 162, 76 }, { 182, 132, 56 } },
                { { 226, 236, 248 }, { 200, 216, 236 } }
            };
            int v = (d < 10) ? 1 : 0;
            r = gm[season][v][0]; g = gm[season][v][1]; b = gm[season][v][2];
            break; }
        case T_GRASS: {
            static const int gc[4][2][3] = {
                { { 106, 200, 98 }, { 88, 178, 86 } },
                { { 82, 176, 88 }, { 64, 150, 72 } },
                { { 200, 152, 70 }, { 172, 122, 54 } },
                { { 222, 232, 244 }, { 194, 210, 230 } }
            };
            int v = (d < 8) ? 1 : 0;
            r = gc[season][v][0]; g = gc[season][v][1]; b = gc[season][v][2];
            break; }
        case T_STONE:
            if (((tx + ty) & 1) == 0) { r = 204; g = 202; b = 188; }
            else { r = 186; g = 186; b = 172; }
            break;
        case T_DIRT: r = 212; g = 182; b = 132; break;
        case T_SOIL: r = 146; g = 110; b = 80; break;
        case T_SAND: r = 242; g = 226; b = 170; break;
        case T_BRIDGE: r = 190; g = 140; b = 92; break;
        case T_PIER: r = 212; g = 168; b = 116; break;
        case T_RAIL: r = 118; g = 104; b = 94; break;
        default: case T_WATER: {
            int wv = ((tx * 3 + ty * 5 + (frames >> 3)) & 7);
            if (foam) { r = 214; g = 240; b = 255; break; }
            if (zone == ZONE_ISLAND) {
                r = 44; g = 184; b = 200;
                if (wv == 0) { r += 26; g += 30; b += 24; }
                else if (wv >= 5) { r -= 8; g -= 14; b -= 14; }
            } else {
                r = 66; g = 142; b = 226;
                if (wv == 0) { r += 42; g += 46; b += 24; }
                else if (wv >= 5) { r -= 10; g -= 16; b -= 18; }
            }
            break; }
    }
    f = 232 + d;   /* 232..263 : subtle per-vertex dither */
    r = clamp255((r * f) >> 8);
    g = clamp255((g * f) >> 8);
    b = clamp255((b * f) >> 8);
    return tcol(r, g, b);
}

static void draw_ground(const Game *g, int season, int frames)
{
    int zone = g->zone, w = zone_w(zone), h = zone_h(zone);
    int cxp = w * 8, cyp = h * 8;
    int z_lo = camz_q - 31600;
    int z_hi = camz_q + 7800;
    int ty_min = z_lo / TQ + (cyp >> 4) - 2;
    int ty_max = z_hi / TQ + (cyp >> 4) + 2;
    int ty;
    if (ty_min < -8) ty_min = -8;
    if (ty_max > h + 7) ty_max = h + 7;
    for (ty = ty_min; ty <= ty_max; ty++) {
        int zt = (ty * 16 - cyp) * PXQ;
        int zb = zt + TQ;
        int yt, yb, tx;
        if (zt < -31900 || zb > 31900) continue;
        if (zb < z_lo || zt > z_hi) continue;
        yt = bend_q(zt);
        yb = bend_q(zb);
        tx = -8;
        while (tx < w + 8) {
            int k0 = kind_at(g, tx, ty);
            int k0s = (k0 == T_WATER) ? 0 : k0;
            int tx1 = tx + 1;
            int txl, txr, xl, xr;
            rgb c_tl, c_tr, c_br, c_bl;
            int foam = 0;
            while (tx1 < w + 8) {
                int k1 = kind_at(g, tx1, ty);
                int k1s = (k1 == T_WATER) ? 0 : k1;
                if (k1s != k0s) break;
                tx1++;
            }
            if (k0 == T_WATER) {
                int nl0 = kind_at(g, tx == -8 ? tx : tx, ty - 1);
                int nl1 = kind_at(g, tx1 - 1, ty - 1);
                foam = (nl0 != T_WATER || nl1 != T_WATER) ? 1 : 0;
            }
            xl = (tx * 16 - cxp) * PXQ;
            xr = (tx1 * 16 - cxp) * PXQ;
            if (xl < -31600) xl = -31600;
            if (xr > 31600) xr = 31600;
            if (xl < xr) {
                txl = (tx < -8) ? -8 : tx;
                txr = (tx1 > w + 8) ? w + 7 : tx1 - 1;
                c_tl = ground_col(k0, txl, ty, season, frames, zone, 0, foam);
                c_tr = ground_col(k0, txr, ty, season, frames, zone, 1, foam);
                c_br = ground_col(k0, txr, ty + 1, season, frames, zone, 2, 0);
                c_bl = ground_col(k0, txl, ty + 1, season, frames, zone, 3, 0);
                glColor(c_tl); vv(xl, yt, zt);
                glColor(c_tr); vv(xr, yt, zt);
                glColor(c_br); vv(xr, yb, zb);
                glColor(c_bl); vv(xl, yb, zb);
            }
            tx = tx1;
        }
    }
}

/* ====================================================================== */
/*  scenery: forest wall, trees, palms, flowers, signs                     */
/* ====================================================================== */
static void draw_clump(int x, int z, int season)
{
    int y = bend_q(z);
    static const int ci[4][2][3] = {
        { { 68, 158, 82 }, { 92, 186, 98 } },
        { { 54, 138, 74 }, { 76, 164, 86 } },
        { { 186, 118, 48 }, { 216, 156, 64 } },
        { { 170, 194, 214 }, { 212, 228, 242 } }
    };
    pyr_lit(x, y + 60, z, y + 2150, 1950, ci[season][0][0], ci[season][0][1], ci[season][0][2]);
    pyr_lit(x, y + 950, z, y + 2950, 1350, ci[season][1][0], ci[season][1][1], ci[season][1][2]);
}

static void draw_tree(int x, int z, int season, int fruit)
{
    int y = bend_q(z);
    static const int ci[4][2][3] = {
        { { 78, 168, 88 }, { 106, 198, 102 } },
        { { 60, 148, 76 }, { 86, 178, 92 } },
        { { 204, 124, 50 }, { 236, 168, 64 } },
        { { 174, 198, 218 }, { 220, 236, 248 } }
    };
    box_lit(x - 180, y, z - 180, x + 180, y + 1150, z + 180, 116, 80, 52);
    pyr_lit(x, y + 900, z, y + 2350, 1500, ci[season][0][0], ci[season][0][1], ci[season][0][2]);
    pyr_lit(x, y + 1600, z, y + 3100, 1100, ci[season][1][0], ci[season][1][1], ci[season][1][2]);
    if (fruit >= IT_APPLE && fruit <= IT_COCONUT) {
        static const int fr[5][3] = {
            { 232, 62, 62 }, { 228, 216, 92 }, { 246, 150, 52 }, { 255, 152, 172 }, { 140, 96, 60 }
        };
        int fi = fruit - IT_APPLE;
        quad_emis(fr[fi][0], fr[fi][1], fr[fi][2], x - 780, x - 440, y + 1520, y + 1860, z + 1080);
        quad_emis(fr[fi][0], fr[fi][1], fr[fi][2], x + 420, x + 760, y + 1780, y + 2120, z + 720);
    }
    add_shadow(x, z, 1350);
}

static void draw_palm(int x, int z)
{
    int y = bend_q(z);
    int top = y + 2500;
    static const int dx[5] = { 3000, 927, -2427, -2427, 927 };
    static const int dz[5] = { 0, 2853, 1763, -1763, -2853 };
    static const int px[5] = { 0, 1180, 680, -680, -1180 };
    static const int pz[5] = { 420, -360, 990, 990, -360 };
    int i;
    box_lit(x - 140, y, z - 140, x + 140, top, z + 140, 152, 114, 72);
    for (i = 0; i < 5; i++) {
        int g = (i & 1) ? 74 : 60;
        glColor(tcol(34, 150 + g, 66));
        vv(x + px[i], top, z + pz[i]);
        vv(x - px[i], top, z - pz[i]);
        vv(x + dx[i] - (px[i] >> 1), top - 560, z + dz[i] - (pz[i] >> 1));
        vv(x + dx[i] + (px[i] >> 1), top - 560, z + dz[i] + (pz[i] >> 1));
    }
    add_shadow(x, z, 1150);
}

static void draw_sign(int x, int z, int y)
{
    box_lit(x - 40, y, z - 40, x + 40, y + 440, z + 40, 126, 88, 54);
    box_lit(x - 280, y + 420, z - 36, x + 280, y + 760, z + 36, 226, 190, 130);
    front_quad(x - 210, x + 210, y + 560, y + 590, z + 44, 118, 82, 48);
    front_quad(x - 210, x + 120, y + 500, y + 530, z + 44, 118, 82, 48);
}

static void draw_flower(int x, int z, int y, int state, int color)
{
    static const int fc[4][3] = { { 255, 140, 180 }, { 255, 224, 96 }, { 250, 250, 250 }, { 240, 92, 104 } };
    if (state == 3) {
        int c = color & 3;
        front_quad(x - 60, x + 60, y, y + 470, z + 4, 76, 176, 84);
        quad_emis(fc[c][0], fc[c][1], fc[c][2], x - 230, x + 230, y + 380, y + 760, z + 8);
        front_quad(x - 50, x + 50, y + 520, y + 700, z + 10, 255, 236, 140);
        add_shadow(x, z, 260);
    } else {
        front_quad(x - 90, x + 90, y, y + 260, z + 4, 112, 202, 112);
    }
}

static void draw_weed(int x, int z, int y)
{
    front_quad(x - 150, x - 30, y, y + 330, z + 4, 96, 176, 88);
    front_quad(x + 20, x + 160, y, y + 260, z + 4, 112, 192, 96);
}

/* ====================================================================== */
/*  buildings                                                              */
/* ====================================================================== */
static int house_resident(const Game *g, int slot)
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

static void window_front(int x, int y, int z, int hw, int hh, int night)
{
    if (night) { glColor(ncol(255, 226, 128)); }
    else glColor(tcol(140, 198, 248));
    vv(x - hw, y, z); vv(x + hw, y, z); vv(x + hw, y + hh, z); vv(x - hw, y + hh, z);
}

static void door_front(int x, int y, int z, int hw, int hh)
{
    glColor(tcol(98, 64, 44));
    vv(x - hw, y, z); vv(x + hw, y, z); vv(x + hw, y + hh, z); vv(x - hw, y + hh, z);
}

/* walls + roof + door + two glowing windows */
static void house_body(int x0, int x1, int zb, int zf, int y0, int wh, int rh,
                       int wr, int wg, int wb, int rr, int rg, int rb, int night, int ped)
{
    int xc = (x0 + x1) >> 1, zc = (zb + zf) >> 1;
    box_lit(x0, y0, zb, x1, y0 + wh, zf, wr, wg, wb);
    if (ped) roof_pediment(x0, x1, zb, zf, y0 + wh, y0 + wh + rh, 220, rr, rg, rb, wr, wg, wb);
    else roof_gable(x0, x1, zb, zf, y0 + wh, y0 + wh + rh, 220, rr, rg, rb, wr, wg, wb);
    door_front(xc, y0, zf + 8, 330, 880);
    {
        int wy = y0 + wh - 780;
        if (x1 - x0 >= 3600) {
            window_front(xc - 1080, wy, zf + 8, 300, 320, night);
            window_front(xc + 1080, wy, zf + 8, 300, 320, night);
        }
    }
    add_shadow(xc, zc, ((x1 - x0) >> 1) + 260);
}

static void draw_building(const Game *g, const StructDef *sd, int night, int frames)
{
    int w = zone_w(g->zone), h = zone_h(g->zone);
    int x0 = (sd->tx * 16 - w * 8) * PXQ;
    int x1 = x0 + sd->tw * TQ;
    int zf = ((sd->ty + sd->th) * 16 - h * 8) * PXQ;
    int zb = zf - sd->th * TQ;
    int xc = (x0 + x1) >> 1, zc = (zb + zf) >> 1;
    int y0 = bend_q(zc);
    int bw = x1 - x0;
    if (!visible(xc, zc, bw)) return;

    switch (sd->kind) {
        case STR_TOWNHALL: {
            int wh = 2900, ty0;
            house_body(x0, x1, zb, zf, y0, wh, 1400, 244, 234, 208, 198, 68, 56, night, 0);
            ty0 = y0 + wh + 150;
            box_lit(xc - 900, ty0, zc - 650, xc + 900, ty0 + 1900, zc + 650, 246, 236, 212);
            pyr_lit(xc, ty0 + 1900, zc, ty0 + 2900, 1150, 72, 96, 162);
            /* clock face + hands (emissive) */
            quad_emis(252, 246, 224, xc - 430, xc + 430, ty0 + 740, ty0 + 1600, zc + 658);
            quad_emis(60, 50, 64, xc - 42, xc + 42, ty0 + 1120, ty0 + 1560, zc + 666);
            quad_emis(60, 50, 64, xc - 42, xc + 250, ty0 + 1080, ty0 + 1150, zc + 666);
            /* flag pole + flag */
            box_lit(xc - 30, ty0 + 2850, zc - 30, xc + 30, ty0 + 3700, zc + 30, 214, 218, 228);
            quad_emis(228, 66, 60, xc + 30, xc + 660, ty0 + 3380, ty0 + 3660, zc + 44);
            quad_emis(228, 66, 60, xc - 660, xc - 30, ty0 + 3380, ty0 + 3660, zc - 44);
            /* front steps */
            box_lit(xc - 900, y0, zf, xc + 900, y0 + 190, zf + 360, 208, 204, 190);
            add_shadow(xc, zc, bw / 2 + 500);
            break; }
        case STR_PLAYERHOUSE: {
            int lv = nl_clamp(g->house_level, 0, 3);
            if (!(g->flags & F_TENT)) { draw_sign(xc, zf + 300, y0); break; }
            if (lv == 0) {
                pyr_lit(xc, y0, zc, y0 + 1800, 1750, 238, 222, 172);
                glColor(tcol(92, 76, 60));
                vv(xc - 520, y0, zf + 10); vv(xc + 520, y0, zf + 10);
                vv(xc, y0 + 1180, zf + 10); vv(xc, y0 + 1180, zf + 10);
                glColor(ncol(255, 232, 150));
                vv(xc - 190, y0, zf + 16); vv(xc + 190, y0, zf + 16);
                vv(xc, y0 + 520, zf + 16); vv(xc, y0 + 520, zf + 16);
                add_shadow(xc, zc, 1750);
            } else {
                int pr = player_color_rgb_tbl[g->player_color][0];
                int pg = player_color_rgb_tbl[g->player_color][1];
                int pb = player_color_rgb_tbl[g->player_color][2];
                int wh = 2000 + lv * 360, rh = 1150 + lv * 180;
                int ex = (lv >= 2) ? 320 : 0;
                house_body(x0 - ex, x1 + ex, zb, zf, y0, wh, rh, 246, 238, 216, pr, pg, pb, night, 0);
                if (lv >= 2)
                    box_lit(xc + 900, y0 + wh + 240, zb + 620, xc + 1320, y0 + wh + rh + 620, zb + 1040, 172, 122, 104);
                if (lv >= 3)
                    box_lit(x0 - 120, y0 + wh + 60, zf, x1 + 120, y0 + wh + 170, zf + 380, 236, 226, 204);
            }
            break; }
        case STR_NPCHOUSE: {
            int c = house_resident(g, sd->arg);
            if (c < 0) { draw_sign(xc, zf + 300, y0); break; }
            {
                int cr = cons_rgb[c][0], cg = cons_rgb[c][1], cb = cons_rgb[c][2];
                int wr = (cr + 255) >> 1, wg = (cg + 255) >> 1, wb = (cb + 255) >> 1;
                if (wr > 242) wr = 242;
                if (wg > 242) wg = 242;
                if (wb > 242) wb = 242;
                house_body(x0, x1, zb, zf, y0, 2100, 1250, wr, wg, wb, (cr * 4) / 5, (cg * 4) / 5, (cb * 4) / 5, night, 0);
            }
            break; }
        case STR_MART: {
            int tier = nl_clamp(g->mart_tier, 1, 3);
            int mr = 70, mg = 150, mb = 220, wh = 2250 + tier * 180;
            if (tier == 2) { mr = 240; mg = 150; mb = 60; }
            else if (tier == 3) { mr = 208; mg = 62; mb = 112; }
            house_body(x0, x1, zb, zf, y0, wh, 1300, 242, 234, 222, mr, mg, mb, night, 0);
            quad_emis(mr + 20 > 255 ? 255 : mr + 20, mg + 20 > 255 ? 255 : mg + 20, mb + 20 > 255 ? 255 : mb + 20,
                      xc - 800, xc + 800, y0 + wh - 330, y0 + wh - 60, zf + 10);
            break; }
        case STR_MUSEUM: {
            int k;
            house_body(x0, x1, zb, zf, y0, 2500, 1100, 236, 228, 208, 204, 196, 178, night, 1);
            for (k = 0; k < 4; k++) {
                int colx = x0 + 420 + (k * (bw - 840)) / 3;
                box_lit(colx - 110, y0, zf, colx + 110, y0 + 2400, zf + 280, 248, 244, 234);
            }
            break; }
        case STR_CAFE: {
            house_body(x0, x1, zb, zf, y0, 2300, 1250, 236, 224, 204, 132, 82, 56, night, 0);
            front_quad(x0 + 160, x1 - 160, y0 + 1420, y0 + 1620, zf + 300, 238, 172, 96);
            box_lit(x0 + 160, y0 + 1400, zf, x1 - 160, y0 + 1430, zf + 300, 150, 100, 62);
            break; }
        case STR_CLOTHES: {
            house_body(x0, x1, zb, zf, y0, 2300, 1250, 250, 230, 238, 228, 96, 150, night, 0);
            front_quad(x0 + 160, x1 - 160, y0 + 1420, y0 + 1620, zf + 300, 244, 128, 176);
            box_lit(x0 + 160, y0 + 1400, zf, x1 - 160, y0 + 1430, zf + 300, 200, 80, 120);
            break; }
        case STR_POST: {
            house_body(x0, x1, zb, zf, y0, 2300, 1250, 246, 240, 228, 58, 108, 192, night, 0);
            box_lit(xc + 1250, y0, zf, xc + 1650, y0 + 760, zf + 420, 216, 64, 60);
            break; }
        case STR_BOOTH: {
            int c = nl_clamp(sd->arg, 0, 2);
            int r0 = c == 0 ? 224 : (c == 1 ? 64 : 230);
            int g0 = c == 0 ? 118 : (c == 1 ? 164 : 178);
            int b0 = c == 0 ? 64 : (c == 1 ? 140 : 74);
            box_lit(x0 + 120, y0, zb + 120, x1 - 120, y0 + 1700, zf - 120, 216, 184, 132);
            pyr_lit(xc, y0 + 1700, zc, y0 + 2720, 1420, r0, g0, b0);
            quad_emis(64, 46, 42, xc - 420, xc + 420, y0, y0 + 780, zf - 110);
            add_shadow(xc, zc, 1150);
            break; }
        case STR_STAND: {
            box_lit(x0 + 200, y0, zb + 200, x1 - 200, y0 + 900, zf - 300, 176, 128, 82);
            box_lit(x0 + 160, y0 + 900, zc - 60, x0 + 340, y0 + 2100, zc + 60, 140, 100, 64);
            box_lit(x1 - 340, y0 + 900, zc - 60, x1 - 160, y0 + 2100, zc + 60, 140, 100, 64);
            roof_gable(x0 + 80, x1 - 80, zc - 220, zc + 220, y0 + 2050, y0 + 2750, 180, 232, 172, 92, 204, 162, 92);
            break; }
        default: break;
    }
    (void)frames;
}

/* ====================================================================== */
/*  public works projects                                                  */
/* ====================================================================== */
static void draw_stone_bridge(void)
{
    int w = zone_w(ZONE_VILLAGE), h = zone_h(ZONE_VILLAGE);
    int bx0 = (17 * 16 - w * 8) * PXQ, bx1 = (19 * 16 - w * 8) * PXQ;
    int bz0 = (14 * 16 - h * 8) * PXQ, bz1 = bz0 + TQ;
    int by = bend_q((bz0 + bz1) >> 1);
    box_lit(bx0, by + 60, bz0, bx1, by + 230, bz1, 178, 178, 170);
    box_lit(bx0, by + 230, bz0, bx1, by + 520, bz0 + 130, 152, 152, 146);
    box_lit(bx0, by + 230, bz1 - 130, bx1, by + 520, bz1, 152, 152, 146);
}

static void draw_pwp_kind(int kind, int x, int z, int night, int frames)
{
    int y = bend_q(z);
    switch (kind) {
        case PWP_FOUNTAIN: {
            int sh = ((frames >> 3) & 3) * 8;
            box_lit(x - 1500, y, z - 1500, x + 1500, y + 520, z + 1500, 204, 204, 196);
            glColor(tcol(84 + sh, 172 + sh, 244));
            vv(x - 1150, y + 540, z + 1150); vv(x + 1150, y + 540, z + 1150);
            vv(x + 1150, y + 540, z - 1150); vv(x - 1150, y + 540, z - 1150);
            box_lit(x - 260, y + 520, z - 260, x + 260, y + 1300, z + 260, 224, 224, 214);
            front_quad(x - 160, x + 160, y + 1300, y + 1720, z + 14, 150, 212, 250);
            add_shadow(x, z, 1900);
            break; }
        case PWP_LAMP: {
            box_lit(x - 70, y, z - 70, x + 70, y + 2250, z + 70, 64, 68, 84);
            box_lit(x - 230, y + 2250, z - 230, x + 230, y + 2720, z + 230, 255, 236, 150);
            if (night) {
                quad_emis(255, 240, 160, x - 250, x + 250, y + 2240, y + 2730, z + 236);
                quad_emis(255, 240, 160, x - 250, x + 250, y + 2240, y + 2730, z - 236);
                add_glow_bb(x, y + 2480, z, 900, 255, 220, 120);
            }
            break; }
        case PWP_BENCH: {
            box_lit(x - 1150, y + 420, z - 340, x + 1150, y + 560, z + 340, 186, 130, 82);
            box_lit(x - 1150, y + 560, z - 340, x + 1150, y + 1120, z - 180, 170, 116, 70);
            box_lit(x - 1000, y, z - 260, x - 800, y + 420, z + 260, 120, 84, 54);
            box_lit(x + 800, y, z - 260, x + 1000, y + 420, z + 260, 120, 84, 54);
            add_shadow(x, z, 1300);
            break; }
        case PWP_FLOWERCLOCK: {
            static const int fc[4][3] = { { 255, 140, 190 }, { 255, 226, 96 }, { 250, 250, 250 }, { 240, 92, 104 } };
            int k;
            box_lit(x - 1400, y, z - 1400, x + 1400, y + 380, z + 1400, 204, 204, 190);
            box_lit(x - 1050, y + 380, z - 1050, x + 1050, y + 520, z + 1050, 84, 168, 96);
            for (k = 0; k < 4; k++) {
                int fx = x + ((k & 1) ? 620 : -620), fz = z + ((k & 2) ? 620 : -620);
                box_lit(fx - 220, y + 520, fz - 220, fx + 220, y + 760, fz + 220, fc[k][0], fc[k][1], fc[k][2]);
            }
            quad_emis(250, 250, 250, x - 420, x + 420, y + 540, y + 660, z + 1060);
            quad_emis(60, 50, 70, x - 36, x + 36, y + 600, y + 900, z + 640);
            quad_emis(60, 50, 70, x - 36, x + 300, y + 660, y + 730, z + 640);
            add_shadow(x, z, 1800);
            break; }
        case PWP_CAMP: {
            int fh = 420 + ((frames / 6) & 3) * 90;
            pyr_lit(x - 450, y, z - 200, y + 1700, 1300, 238, 202, 128);
            glColor(tcol(92, 70, 52));
            vv(x - 450 - 430, y, z - 200 + 1280); vv(x - 450 + 430, y, z - 200 + 1280);
            vv(x - 450, y + 1050, z - 200 + 1280); vv(x - 450, y + 1050, z - 200 + 1280);
            box_lit(x + 640, y, z + 140, x + 820, y + 220, z + 400, 110, 76, 50);
            box_lit(x + 780, y, z + 30, x + 1080, y + 220, z + 190, 110, 76, 50);
            quad_emis(255, 154 + (int)((frames / 5) & 1) * 40, 52, x + 760, x + 1040, y + 180, y + 180 + fh, z + 420);
            add_glow_bb(x + 900, y + 420, z + 420, 850, 255, 150, 70);
            add_shadow(x - 450, z - 200, 1300);
            break; }
        case PWP_LIGHTHOUSE: {
            int a = (frames * 3) & 32767;
            int dx = sinLerp(a), dz = cosLerp(a);
            int ly = y + 2850;
            int fx = x + ((dx * 9011) >> 12), fz = z + ((dz * 9011) >> 12);
            int pxn = (-(dz * 150)) >> 12, pzn = (dx * 150) >> 12;
            int pxf = (-(dz * 760)) >> 12, pzf = (dx * 760) >> 12;
            box_lit(x - 850, y, z - 850, x + 850, y + 620, z + 850, 244, 242, 232);
            box_lit(x - 700, y + 620, z - 700, x + 700, y + 1250, z + 700, 222, 74, 62);
            box_lit(x - 620, y + 1250, z - 620, x + 620, y + 2350, z + 620, 244, 242, 232);
            box_lit(x - 520, y + 2350, z - 520, x + 520, y + 3350, z + 520, 250, 240, 170);
            quad_emis(255, 244, 160, x - 380, x + 380, y + 2560, y + 3160, z + 524);
            quad_emis(255, 244, 160, x - 380, x + 380, y + 2560, y + 3160, z - 524);
            pyr_lit(x, y + 3350, z, y + 4020, 660, 222, 74, 62);
            add_glow_quad(x, ly - 140, z, x, ly + 140, z, fx, ly + 720, fz, fx, ly - 720, fz, 255, 244, 170);
            add_glow_quad(x - pxn, ly, z - pzn, x + pxn, ly, z + pzn,
                          fx + pxf, ly, fz + pzf, fx - pxf, ly, fz - pzf, 255, 244, 170);
            add_glow_bb(x, ly, z, 720, 255, 240, 160);
            add_shadow(x, z, 1700);
            break; }
        case PWP_BELL: {
            box_lit(x - 800, y, z - 800, x + 800, y + 2350, z + 800, 212, 204, 188);
            quad_emis(46, 42, 60, x - 330, x + 330, y, y + 1080, z + 806);
            quad_emis(250, 206, 84, x - 260, x + 260, y + 1240, y + 1760, z + 812);
            pyr_lit(x, y + 2350, z, y + 3380, 1150, 244, 196, 72);
            box_lit(x - 40, y + 3300, z - 40, x + 40, y + 3950, z + 40, 250, 216, 96);
            add_glow_bb(x, y + 3500, z, 620, 255, 226, 130);
            add_shadow(x, z, 1900);
            break; }
        default: break;
    }
}

/* ====================================================================== */
/*  player 3D character & textured pickle villagers                        */
/* ====================================================================== */
static void draw_player(const Game *g)
{
    int cxp = zone_w(g->zone) * 8, cyp = zone_h(g->zone) * 8;
    int x = (g->px - cxp) * PXQ, z = (g->py - cyp) * PXQ;
    int y = bend_q(z);
    int walk = g->moving ? ((g->frames / 6) & 1) : 0;
    int dir = (int)g->pdir;
    int bob = walk ? 90 : 0;
    int br = shirt_rgb[g->shirt & 3][0], bg2 = shirt_rgb[g->shirt & 3][1], bb = shirt_rgb[g->shirt & 3][2];
    int hr = hat_rgb[g->hat & 3][0], hg = hat_rgb[g->hat & 3][1], hb = hat_rgb[g->hat & 3][2];
    int hy = y + 2250 + bob;
    add_shadow(x, z, 950);
    /* legs / feet */
    box_lit(x - 560, y, z - 360, x - 80, y + 520, z + 380, 70, 62, 84);
    box_lit(x + 80, y, z - 360, x + 560, y + 520, z + 380, 70, 62, 84);
    /* body + arms */
    box_lit(x - 720, y + 460 + bob, z - 520, x + 720, y + 1460 + bob, z + 520, br, bg2, bb);
    box_lit(x - 1040, y + 560 + bob, z - 300, x - 720, y + 1320 + bob, z + 300, br, bg2, bb);
    box_lit(x + 720, y + 560 + bob, z - 300, x + 1040, y + 1320 + bob, z + 300, br, bg2, bb);
    /* head */
    box_lit(x - 760, y + 1460 + bob, z - 560, x + 760, y + 2250 + bob, z + 560, 246, 214, 172);
    /* eyes on the facing side */
    if (dir == 0) {
        quad_emis(48, 38, 44, x - 430, x - 250, y + 1760 + bob, y + 1960 + bob, z + 566);
        quad_emis(48, 38, 44, x + 250, x + 430, y + 1760 + bob, y + 1960 + bob, z + 566);
    } else if (dir == 2) {
        quad_emis(48, 38, 44, x - 766, y + 1760 + bob, y + 1960 + bob, z - 300, z - 60);
        quad_emis(48, 38, 44, x - 766, y + 1760 + bob, y + 1960 + bob, z + 60, z + 300);
    } else if (dir == 3) {
        quad_emis(48, 38, 44, x + 766, y + 1760 + bob, y + 1960 + bob, z - 300, z - 60);
        quad_emis(48, 38, 44, x + 766, y + 1760 + bob, y + 1960 + bob, z + 60, z + 300);
    }
    /* hat (brim + crown + band) or hair */
    if (g->hat != 0) {
        box_lit(x - 1160, hy, z - 1160, x + 1160, hy + 160, z + 1160, hr, hg, hb);
        box_lit(x - 770, hy + 160, z - 770, x + 770, hy + 700, z + 770, hr, hg, hb);
        box_lit(x - 790, hy + 140, z - 790, x + 790, hy + 250, z + 790, (hr * 3) / 4, (hg * 3) / 4, (hb * 3) / 4);
    } else {
        box_lit(x - 770, hy, z - 700, x + 770, hy + 240, z + 700, 72, 54, 46);
    }
}

/* textured quad with (u, v) in texel coordinates */
static void tex_quad(int x0, int x1, int y0, int y1, int z, int u0, int v0, int u1, int v1, rgb mod)
{
    glColor(mod);
    glTexCoord2t16(inttot16(u0), inttot16(v0)); vv(x0, y1, z);
    glTexCoord2t16(inttot16(u1), inttot16(v0)); vv(x1, y1, z);
    glTexCoord2t16(inttot16(u1), inttot16(v1)); vv(x1, y0, z);
    glTexCoord2t16(inttot16(u0), inttot16(v1)); vv(x0, y0, z);
}

static void draw_actors_tex(const Game *g)
{
    int i;
    rgb mod = tcol(255, 255, 255);
    rgb slab = tcol(26, 26, 40);
    for (i = 0; i < actor_n; i++) {
        int c = actor_c[i], x = actor_x[i], z = actor_z[i];
        int y = bend_q(z) + actor_bob[i];
        int hw = 1180, h = 2360;
        int u0 = (c & 3) * 16, v0 = 192 + (c >> 2) * 16;
        /* dark extruded back slab, then the coloured front */
        tex_quad(x - hw + 160, x + hw + 160, y + 130, y + 130 + h, z - 20, u0, v0, u0 + 10, v0 + 10, slab);
        tex_quad(x - hw, x + hw, y, y + h, z + 10, u0, v0, u0 + 10, v0 + 10, mod);
    }
    (void)g;
}

static void draw_actors_feet(const Game *g)
{
    int i;
    (void)g;
    for (i = 0; i < actor_n; i++) {
        int x = actor_x[i], z = actor_z[i];
        int y = bend_q(z);
        front_quad(x - 560, x - 160, y, y + 250, z + 60, 58, 48, 60);
        front_quad(x + 160, x + 560, y, y + 250, z + 60, 58, 48, 60);
        add_shadow(x, z, 950);
    }
}

/* ====================================================================== */
/*  sky (drawn in view space with an identity model-view, far plane)       */
/* ====================================================================== */
static void draw_sky_view(int phase, int frames)
{
    int i;
    int cr = (S_TOP[0] + 510) >> 1, cg = (S_TOP[1] + 510) >> 1, cb = (S_TOP[2] + 510) >> 1;
    if (cr > 255) cr = 255;
    if (cg > 255) cg = 255;
    if (cb > 255) cb = 255;
    /* below the horizon line */
    glColor(ncol(S_HOR[0], S_HOR[1], S_HOR[2]));
    vv(-26624, -19660, -30720); vv(26624, -19660, -30720); vv(26624, 13600, -30720); vv(-26624, 13600, -30720);
    /* gradient from the horizon color to the zenith color */
    glColor(ncol(S_HOR[0], S_HOR[1], S_HOR[2]));
    vv(-26624, 13600, -30700); vv(26624, 13600, -30700);
    glColor(ncol(S_TOP[0], S_TOP[1], S_TOP[2]));
    vv(26624, 19920, -30700); vv(-26624, 19920, -30700);
    if (phase == TIME_NIGHT) {
        quad_emis(226, 230, 250, 2600, 3300, 2500, 3200, -30690);
        for (i = 0; i < 14; i++) {
            int sx = -5600 + (int)((gh((uint32_t)i, 91u) % 12000u));
            int sy = 14200 + (int)((gh((uint32_t)i, 37u) % 4600u));
            glColor(ncol((i & 1) ? 220 : 180, (i & 1) ? 228 : 196, 255));
            vv(sx, sy, -30690); vv(sx + 80, sy, -30690); vv(sx + 80, sy + 80, -30690); vv(sx, sy + 80, -30690);
        }
    } else if (phase == TIME_SUNSET) {
        quad_emis(255, 184, 120, 2300, 3500, 14000, 15200, -30690);
        quad_emis(255, 224, 160, 2550, 3250, 14250, 14950, -30688);
    } else if (phase == TIME_MORNING) {
        quad_emis(255, 238, 196, -3900, -2900, 16000, 17000, -30690);
    } else {
        quad_emis(255, 248, 200, 2900, 3900, 15600, 16600, -30690);
    }
    for (i = 0; i < 3; i++) {
        int cx = -4300 + i * 3200 + (int)((frames / 8 + i * 900) % 9000) - 4500;
        int cy = 15600 + i * 700;
        if (cx < -5200) cx = -5200;
        if (cx > 3400) cx = 3400;
        quad_emis(cr, cg, cb, cx, cx + 1900, cy, cy + 440, -30695);
        quad_emis(cr, cg, cb, cx + 520, cx + 1420, cy + 440, cy + 740, -30695);
    }
}

/* ====================================================================== */
/*  HUD "A" action bubble projected with the same camera                   */
/* ====================================================================== */
static void project_point(int X, int Y, int Z, int *sx, int *sy)
{
    int dx = X - cam_x_q;
    int dy = Y - CAM_HEIGHT;
    int dz = Z - (cam_z_q + CAM_DIST);
    int yv = (dy * PK_UPY + dz * PK_UPZ) >> 12;
    int zv = (dy * PK_FY + dz * PK_FZ) >> 12;
    int xn, yn, ynd;
    if (zv >= -260) { *sx = -1000; *sy = -1000; return; }
    xn = (int)(((long long)dx * PK_KX) >> 12);
    yn = (int)(((long long)yv * PK_KY) >> 12);
    ynd = (int)(((long long)yn << 12) / (-zv));
    *sx = 128 + (int)((((long long)xn << 12) / (-zv)) >> 5);
    *sy = 96 - (ynd >> 5);
}

static void hud_prompt(const Game *g, uint16_t *fb)
{
    int X, Z, Y, sx, sy, bounce, bx, byy;
    int cxp = zone_w(g->zone) * 8, cyp = zone_h(g->zone) * 8;
    if (g->state != ST_PLAY || g->bot_mode != BOT_HUD || g->dlg.active || g->cs.active || g->act_kind == ACT_NONE) return;
    X = (g->act_wx - cxp) * PXQ;
    Z = (g->act_wy - cyp) * PXQ;
    Y = bend_q(Z) + 3200;
    project_point(X, Y, Z, &sx, &sy);
    if (sx < -30 || sx > 286 || sy < -10 || sy > 216) return;
    bounce = ((g->frames / 10) & 1) ? 2 : 0;
    bx = sx - 8;
    byy = sy - 34 - bounce;
    if (bx < 2) bx = 2;
    if (bx > VIEW_W - 18) bx = VIEW_W - 18;
    if (byy < 2) byy = 2;
    gfx_fill_round_rect(fb, bx, byy, 16, 15, 5, RGB8(255, 214, 90));
    gfx_fill_round_rect(fb, bx + 1, byy + 1, 14, 13, 4, RGB8(40, 50, 80));
    gfx_text_center(fb, bx + 8, byy + 3, "A", RGB8(255, 214, 90), 1);
    gfx_fill_tri(fb, bx + 5, byy + 15, bx + 11, byy + 15, bx + 8, byy + 19, RGB8(255, 214, 90));
}

/* ====================================================================== */
/*  texture: 256x256 GL_RGBA = HUD (rows 0..191) + consonant atlas (192+)  */
/* ====================================================================== */
static void build_atlas(void)
{
    int c, i, x, y;
    for (y = 192; y < 256; y++)
        for (x = 0; x < 256; x++) hud_buf[y * 256 + x] = 0;
    for (c = 0; c < CONS_TOTAL; c++) {
        int u0 = (c & 3) * 16, v0 = 192 + (c >> 2) * 16;
        u16 body = (u16)(0x8000 | (cons_rgb[c][0] >> 3) | ((cons_rgb[c][1] >> 3) << 5) | ((cons_rgb[c][2] >> 3) << 10));
        u16 wh = (u16)(0x8000 | 31 | (31 << 5) | (31 << 10));
        u16 dk = (u16)(0x8000 | 1 | (1 << 5) | (4 << 10));
        for (y = 0; y < 10; y++) {
            uint16_t bits = kr_jamo_single[c][y];
            for (x = 0; x < 10; x++)
                if (bits & (1u << x)) hud_buf[(v0 + y) * 256 + u0 + x] = body;
        }
        for (i = 0; i < 2; i++) {
            int ex = u0 + (i ? 6 : 2), ey = v0 + 2;
            hud_buf[ey * 256 + ex] = wh;
            hud_buf[ey * 256 + ex + 1] = wh;
            hud_buf[(ey + 1) * 256 + ex] = wh;
            hud_buf[(ey + 1) * 256 + ex + 1] = wh;
            hud_buf[(ey + 1) * 256 + ex + (i ? 0 : 1)] = dk;
        }
    }
}

/* ====================================================================== */
/*  frame                                                                  */
/* ====================================================================== */
static void collect_actors(const Game *g, int night)
{
    int i, cxp = zone_w(g->zone) * 8, cyp = zone_h(g->zone) * 8;
    (void)night;
    actor_n = 0;
    for (i = 0; i < CONS_TOTAL; i++) {
        int wx, wy, X, Z;
        if (!npc_active(g, i)) continue;
        if (npc_zone(g, i) != g->zone) continue;
        if (i == CONS_BIEUP && g->zone == ZONE_VILLAGE && (g->flags & F_MAIN_OPEN)) continue;
        if (i == CONS_BIEUP && g->zone == ZONE_MAIN && !(g->flags & F_MAIN_OPEN)) continue;
        npc_world_pos(g, i, &wx, &wy);
        X = (wx - cxp) * PXQ; Z = (wy - cyp) * PXQ;
        if (!visible(X, Z, 1600)) continue;
        if (actor_n >= ACTOR_MAX) break;
        actor_c[actor_n] = i; actor_x[actor_n] = X; actor_z[actor_n] = Z;
        actor_bob[actor_n] = ((((g->frames / 14) + i) % 16) < 8) ? 110 : 20;
        actor_n++;
    }
    /* campsite visitor */
    if (g->zone == ZONE_VILLAGE && g->camp_visitor >= 0 && g->camp_visitor < CONS_TOTAL) {
        int p;
        for (p = 0; p < PWP_FREE_PLOTS && actor_n < ACTOR_MAX; p++) {
            if (g->plot_pwp[p] == PWP_CAMP) {
                int tx, ty, k;
                pwp_plot_info(p, &tx, &ty, &k);
                {
                    int X = ((tx * 16 + 8 + 12) - cxp) * PXQ, Z = ((ty * 16 + 12) - cyp) * PXQ;
                    if (visible(X, Z, 1600)) {
                        actor_c[actor_n] = g->camp_visitor; actor_x[actor_n] = X; actor_z[actor_n] = Z;
                        actor_bob[actor_n] = (((g->frames / 16) & 1) ? 70 : 0);
                        actor_n++;
                    }
                }
            }
        }
    }
}

static void emit_shadows(void)
{
    int i;
    for (i = 0; i < sh_n; i++) {
        int x = sh_x[i], z = sh_z[i], r = sh_r[i];
        int y = bend_q(z) + (z > camz_q ? 26 : ((camz_q - z) >> 9) + 26);
        int rz = (r * 7) >> 4;
        glColor(RGB15(0, 0, 6));
        vv(x - r, y, z - rz); vv(x + r, y, z - rz); vv(x + r, y, z + rz); vv(x - r, y, z + rz);
    }
}

static void emit_glows(void)
{
    int i, k;
    for (i = 0; i < glw_n; i++) {
        glColor(glw_c[i]);
        for (k = 0; k < 4; k++) vv(glw_x[i][k], glw_y[i][k], glw_z[i][k]);
    }
}

static int fog_density(int i)
{
    /* 15-bit Z-buffer depth index: 0..16 -> clear (near), 17..20 -> fade to the sky */
    if (i <= 16) return 0;
    if (i == 17) return 30;
    if (i == 18) return 75;
    if (i == 19) return 108;
    return 127;
}

void gx3d_render(const Game *g)
{
    int phase = day_phase(g->day_time);
    int season = season_of(g);
    int weather = weather_of(g);
    int night = (phase == TIME_NIGHT || phase == TIME_SUNSET);
    int zone = g->zone;
    int cxp = zone_w(zone) * 8, cyp = zone_h(zone) * 8;
    int px3, pz3, i;

    phase_setup(phase, season, weather);

    /* smooth camera follow (snap on save load / zone change) */
    px3 = (g->px - cxp) * PXQ;
    pz3 = (g->py - cyp) * PXQ;
    if (last_zone != zone || g->camera_snap || !cam_init) {
        cam_x_q = px3; cam_z_q = pz3; last_zone = zone; cam_init = 1;
    } else {
        cam_x_q += (px3 - cam_x_q) >> 2;
        cam_z_q += (pz3 - cam_z_q) >> 3;
    }
    camz_q = cam_z_q;

    /* HUD overlay -> GL_RGBA texture rows 0..191 */
    render_world_hud(g, hud_buf);
    hud_prompt(g, hud_buf);
    if (tex_vram) {
        DC_FlushRange(hud_buf, 256 * 192 * 2);
        dmaCopyWords(3, hud_buf, tex_vram, 256 * 192 * 2);
    }

    /* ---- 3D state ---- */
    glViewport(0, 0, 255, 191);
    glClearColor((u8)S_HOR5[0], (u8)S_HOR5[1], (u8)S_HOR5[2], 31);
    glClearPolyID(0);
    glClearDepth(GL_MAX_DEPTH);
    glAlphaFunc(0);
    glFogColor((u8)S_HOR5[0], (u8)S_HOR5[1], (u8)S_HOR5[2], 31);
    glFogShift(FOG_SHIFT);
    glFogOffset(FOG_OFF);
    for (i = 0; i < 32; i++) glFogDensity(i, fog_density(i));

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspectivef32(FOVY_UNITS, ASPECT_F32, NEAR_F32, CLIP_FAR);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    gluLookAtf32(cam_x_q, CAM_HEIGHT, cam_z_q + CAM_DIST,
                 cam_x_q, CAM_TY, cam_z_q + CAM_TDZ, 0, 4096, 0);
    /* directional sunlight/moonlight (beam direction: from the south-east sky down to the north-west) */
    glLight(0, RGB15(31, 31, 31), floattov10(-0.42f), floattov10(-0.74f), floattov10(-0.52f));

    sh_n = 0; glw_n = 0;

    /* ================= opaque, untextured ================= */
    glBindTexture(0, 0);
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE | POLY_FOG | POLY_FORMAT_LIGHT0);
    glBegin(GL_QUADS);
    draw_ground(g, season, g->frames);

    /* scenery: forest wall / trees / palms */
    {
        int w = zone_w(zone), h = zone_h(zone), tx, ty;
        for (ty = 0; ty < h; ty++) {
            for (tx = 0; tx < w; tx++) {
                char c = (char)map_char(g, zone, tx, ty);
                int X = ((tx * 16 + 8) - cxp) * PXQ;
                int Z = ((ty * 16 + 8) - cyp) * PXQ;
                if (c == 'T') {
                    if (!visible(X, Z, 2400)) continue;
                    if (zone == ZONE_ISLAND) draw_palm(X, Z);
                    else if (((tx + ty) & 1) == 0) draw_clump(X, Z, season);
                } else if (c == '#') {
                    char cl = (tx > 0) ? (char)map_char(g, zone, tx - 1, ty) : ' ';
                    char cu = (ty > 0) ? (char)map_char(g, zone, tx, ty - 1) : ' ';
                    if (cl == '#' || cu == '#') continue;
                    if (!visible(X, Z, 2000)) continue;
                    draw_tree(X, Z, season, 0);
                }
            }
        }
        if (zone == ZONE_VILLAGE) {
            for (i = 0; i < FRUIT_TREE_COUNT; i++) {
                int ftx, fty, item, X, Z;
                fruit_tree_tile(i, &ftx, &fty, &item);
                X = ((ftx * 16 + 8) - cxp) * PXQ;
                Z = ((fty * 16 + 8) - cyp) * PXQ;
                if (visible(X, Z, 2000)) draw_tree(X, Z, season, item);
            }
        }
    }

    /* structures */
    for (i = 0; i < struct_count_zone(zone); i++) {
        const StructDef *sd = struct_get(g, zone, i);
        if (sd) draw_building(g, sd, night, g->frames);
    }

    /* PWP + flower beds + weeds */
    if (zone == ZONE_VILLAGE) {
        int w = zone_w(zone), h = zone_h(zone);
        for (i = 0; i < PWP_SITE_COUNT; i++) {
            int ptx, pty, pkind, kind = -1, built = 0, X, Z;
            pwp_plot_info(i, &ptx, &pty, &pkind);
            if (i < PWP_FREE_PLOTS) {
                if (g->plot_pwp[i] != 0xFF) { kind = g->plot_pwp[i]; built = 1; }
            } else if (pwp_is_built(g, pkind)) { kind = pkind; built = 1; }
            X = ((ptx * 16 + 8) - w * 8) * PXQ;
            Z = ((pty * 16 + 8) - h * 8) * PXQ;
            if (i == 6) {
                if (built) draw_stone_bridge();
                else if (visible(X, Z, 1200)) draw_sign(X, Z, bend_q(Z));
                continue;
            }
            if (!visible(X, Z, 2600)) continue;
            if (built) draw_pwp_kind(kind, X, Z, night, g->frames);
            else draw_sign(X, Z, bend_q(Z));
        }
        for (i = 0; i < BED_MAX; i++) {
            int wx, wy, X, Z;
            if (g->fl_state[i] == 0) continue;
            flower_screen_pos(i, &wx, &wy);
            X = (wx - cxp) * PXQ; Z = (wy - cyp) * PXQ;
            if (!visible(X, Z, 600)) continue;
            draw_flower(X, Z, bend_q(Z), g->fl_state[i], g->fl_color[i]);
        }
        for (i = 0; i < g->weed_n; i++) {
            int X, Z;
            if (!g->weeds[i].on) continue;
            X = (g->weeds[i].tx * 16 + 8 - cxp) * PXQ;
            Z = (g->weeds[i].ty * 16 + 12 - cyp) * PXQ;
            if (visible(X, Z, 600)) draw_weed(X, Z, bend_q(Z));
        }
    }

    /* player 3D character + pickle villagers (feet) */
    draw_player(g);
    collect_actors(g, night);
    draw_actors_feet(g);
    glEnd();

    /* ================= opaque, textured villagers ================= */
    glBindTexture(0, tex_id);
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE | POLY_FOG | POLY_FORMAT_LIGHT0);
    glBegin(GL_QUADS);
    draw_actors_tex(g);
    glEnd();

    /* ================= translucent ground shadows ================= */
    if (sh_n > 0) {
        glPolyFmt(POLY_ALPHA(14) | POLY_CULL_NONE | POLY_FOG | POLY_ID(0));
        glBegin(GL_QUADS);
        emit_shadows();
        glEnd();
    }
    /* ================= translucent glows / lighthouse beam ================= */
    if (glw_n > 0) {
        glPolyFmt(POLY_ALPHA(11) | POLY_CULL_NONE | POLY_ID(1));
        glBegin(GL_QUADS);
        emit_glows();
        glEnd();
    }

    /* ================= sky (view space, identity model-view) ================= */
    glBindTexture(0, 0);
    glPushMatrix();
    glLoadIdentity();
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE);
    glBegin(GL_QUADS);
    draw_sky_view(phase, g->frames);
    glEnd();
    glPopMatrix(1);

    /* ================= HUD overlay quad (clip space) ================= */
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glBindTexture(0, tex_id);
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE);
    glBegin(GL_QUADS);
    glColor(RGB15(31, 31, 31));
    glTexCoord2t16(inttot16(0), inttot16(0));     vv(-4096, 4096, -1);
    glTexCoord2t16(inttot16(256), inttot16(0));   vv(4096, 4096, -1);
    glTexCoord2t16(inttot16(256), inttot16(192)); vv(4096, -4096, -1);
    glTexCoord2t16(inttot16(0), inttot16(192));   vv(-4096, -4096, -1);
    glEnd();

    /* DEBUG: untextured red quad + textured atlas-glyph quad */
    glBindTexture(0, 0);
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE);
    glBegin(GL_QUADS);
    glColor(RGB15(31, 0, 0));
    vv(-1024, -1024, -2); vv(1024, -1024, -2); vv(1024, 1024, -2); vv(-1024, 1024, -2);
    glEnd();
    glBindTexture(0, tex_id);
    glPolyFmt(POLY_ALPHA(31) | POLY_CULL_NONE);
    glBegin(GL_QUADS);
    glColor(RGB15(31, 31, 31));
    glTexCoord2t16(inttot16(0), inttot16(192)); vv(1500, -500, -2);
    glTexCoord2t16(inttot16(10), inttot16(192)); vv(2500, -500, -2);
    glTexCoord2t16(inttot16(10), inttot16(202)); vv(2500, -1500, -2);
    glTexCoord2t16(inttot16(0), inttot16(202)); vv(1500, -1500, -2);
    glEnd();

    glFlush(0);
}

/* ====================================================================== */
/*  mode switch                                                            */
/* ====================================================================== */
void gx3d_enter(void)
{
    videoSetMode(MODE_0_3D);
    vramSetBankA(VRAM_A_TEXTURE);
    if (!gx_ready) {
        glInit();
        glEnable(GL_TEXTURE_2D);
        glEnable(GL_BLEND);
        glEnable(GL_ALPHA_TEST);
        glEnable(GL_FOG);
        glAlphaFunc(0);
        glGenTextures(1, &tex_id);
        glBindTexture(0, tex_id);
        memset(hud_buf, 0, sizeof(hud_buf));
        build_atlas();
        glTexImage2D(0, 0, GL_RGBA, TEXTURE_SIZE_256, TEXTURE_SIZE_256, 0, TEXGEN_OFF, NULL);
        tex_vram = (u16 *)glGetTexturePointer(tex_id);
        if (tex_vram) {
            DC_FlushRange(hud_buf, sizeof(hud_buf));
            dmaCopyWords(3, hud_buf, tex_vram, sizeof(hud_buf));
        }
        gx_ready = 1;
    } else {
        /* bank A was the 2D bitmap while the title/cutscene was up: re-upload */
        glBindTexture(0, tex_id);
        glTexImage2D(0, 0, GL_RGBA, TEXTURE_SIZE_256, TEXTURE_SIZE_256, 0, TEXGEN_OFF, NULL);
        tex_vram = (u16 *)glGetTexturePointer(tex_id);
        memset(hud_buf, 0, sizeof(hud_buf));
        build_atlas();
        if (tex_vram) {
            DC_FlushRange(hud_buf, sizeof(hud_buf));
            dmaCopyWords(3, hud_buf, tex_vram, sizeof(hud_buf));
        }
    }
    cam_init = 0;
    last_zone = -1;
}

void gx3d_leave(void)
{
    videoSetMode(MODE_5_2D);
    vramSetBankA(VRAM_A_MAIN_BG);
    bgInit(3, BgType_Bmp16, BgSize_B16_256x256, 0, 0);
}

#endif /* ARM9 */

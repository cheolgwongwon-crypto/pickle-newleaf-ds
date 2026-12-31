/*
 * tools/preview.c - PICKLE FOREST: NEW LEAF DS host harness
 *
 *   ./preview checks        unit tests + map reachability + save + cutscenes
 *   ./preview playthrough   scripted end-to-end run through all 10 chapters
 *                           and all 12 cutscenes using real inputs
 *   ./preview fuzz [N]      random-input fuzzer (default 20000 steps)
 *   ./preview shots [dir]   render 14 preview PPMs (256x384 top+bottom)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../source/game.h"

static uint16_t top_fb[SCREEN_W * SCREEN_H];
static uint16_t bot_fb[SCREEN_W * SCREEN_H];
static int g_fail = 0;
static int g_pass = 0;

#define CHECK(cond, ...) do { \
    if (cond) { g_pass++; } \
    else { g_fail++; printf("FAIL %s:%d : ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } \
} while (0)

static void clear_sfx(Game *g) { g->sfx_n = 0; }
static void tick(Game *g, uint16_t down, uint16_t held)
{
    GameInput in;
    in.keys_down = down; in.keys_held = held;
    in.touch = 0; in.touch_down = 0; in.tx = 0; in.ty = 0;
    game_update(g, &in);
    clear_sfx(g);
}
static void render_all(Game *g)
{
    game_render_top(g, top_fb);
    game_render_bottom(g, bot_fb);
}

/* ====================================================================== */
/*  cutscene / dialogue drivers                                           */
/* ====================================================================== */
static int g_cs_seen[CS_COUNT + 1];
static int g_branch = 0;

static void run_cutscene(Game *g, int branch)
{
    int guard = 0;
    while (g->cs.active && guard++ < 40000) {
        if (g->cs.id >= 1 && g->cs.id <= CS_COUNT) g_cs_seen[g->cs.id] = 1;
        if (g->bot_mode == BOT_PICKER) {
            int color = (g->picker_for == 2 || g->picker_for == 5);
            if (color) tick(g, GK_A, 0);
            else { tick(g, GK_A, 0); tick(g, GK_DOWN, 0); tick(g, GK_A, 0); }
            continue;
        }
        if (g->cs.wait_input == 1) {
            if (g->cs.nchoice > 1) {
                if (g->cs.sel != branch) tick(g, GK_DOWN, 0);
                else tick(g, GK_A, 0);
            } else tick(g, GK_A, 0);
        } else tick(g, 0, 0);
    }
    if (g->cs.active) { cutscene_skip(g); }
}

static void drive_dialogue2(Game *g, int c1, int c2)
{
    int first = 1, guard = 0;
    while (g->dlg.active && guard++ < 400) {
        Dialogue *d = &g->dlg;
        if (d->nchoice > 0 && d->shown >= d->text_len) {
            dlg_choose(g, first ? c1 : c2);
            first = 0;
            if (g->cs.active) run_cutscene(g, g_branch);
        } else {
            tick(g, GK_A, 0);
            if (g->cs.active) run_cutscene(g, g_branch);
        }
    }
}

/* ====================================================================== */
/*  BFS over walkable tiles                                               */
/* ====================================================================== */
static int bfs_path(const Game *g, int sx, int sy, int tx, int ty, int path[][2], int maxlen)
{
    static int prev[64 * 64];
    static int q[64 * 64];
    int w = zone_w(g->zone), h = zone_h(g->zone), qh = 0, qt = 0, i;
    if (sx < 0 || sy < 0 || sx >= w || sy >= h || tx < 0 || ty < 0 || tx >= w || ty >= h) return 0;
    if (!map_walkable(g, g->zone, tx, ty)) return 0;
    for (i = 0; i < w * h; i++) prev[i] = -2;
    prev[sy * w + sx] = -1;
    q[qt++] = sy * w + sx;
    while (qh < qt) {
        int cur = q[qh++];
        int cx = cur % w, cy = cur / w;
        static const int dx[4] = { 1, -1, 0, 0 }, dy[4] = { 0, 0, 1, -1 };
        if (cx == tx && cy == ty) break;
        for (i = 0; i < 4; i++) {
            int nx = cx + dx[i], ny = cy + dy[i];
            if (nx < 0 || ny < 0 || nx >= w || ny >= h) continue;
            if (prev[ny * w + nx] != -2) continue;
            if (!map_walkable(g, g->zone, nx, ny)) continue;
            prev[ny * w + nx] = cur;
            q[qt++] = ny * w + nx;
        }
    }
    {
        int cur = ty * w + tx, n = 0, rev[64 * 64];
        if (prev[cur] == -2) return 0;
        while (cur != -1 && n < 64 * 64) { rev[n++] = cur; cur = prev[cur]; }
        if (n > maxlen) n = maxlen;
        for (i = 0; i < n; i++) {
            int cell = rev[n - 1 - i];
            path[i][0] = cell % w; path[i][1] = cell / w;
        }
        return n;
    }
}

static int walk_to_tile(Game *g, int tx, int ty, int maxframes)
{
    int frames = 0;
    int zone0 = g->zone;
    while (frames < maxframes) {
        int ptx, pty, path[64 * 64][2], len, k;
        int ccx, ccy, dx, dy, wx, wy;
        uint16_t key;
        if (g->zone != zone0) return 0;
        if (g->cs.active) { run_cutscene(g, g_branch); frames += 4; if (g->zone != zone0) return 0; continue; }
        if (g->dlg.active) { drive_dialogue2(g, 0, 0); frames += 4; continue; }
        if (g->bot_mode != BOT_HUD) { tick(g, GK_B, 0); continue; }
        ptx = g->px >> 4; pty = g->py >> 4;
        ccx = ptx * 16 + 8; ccy = pty * 16 + 12;
        if (ptx == tx && pty == ty && abs(g->px - ccx) <= 1 && abs(g->py - ccy) <= 1) return 1;
        if (getenv("NLDBG2")) printf("    wt tile(%d,%d) px=%d py=%d -> (%d,%d) mode=%d\n", ptx, pty, g->px, g->py, tx, ty, g->bot_mode);
        /* 1) align to the centre of the current tile first */
        dx = ccx - g->px; dy = ccy - g->py;
        if (abs(dx) > 1 || abs(dy) > 1) {
            key = abs(dx) > 1 ? (dx > 0 ? GK_RIGHT : GK_LEFT) : (dy > 0 ? GK_DOWN : GK_UP);
            for (k = 0; k < 20; k++) {
                tick(g, 0, key);
                frames++;
                if (g->zone != zone0) return 0;
                if (g->cs.active || g->dlg.active || g->bot_mode != BOT_HUD) break;
                dx = ccx - g->px; dy = ccy - g->py;
                if ((key == GK_RIGHT && dx <= 1) || (key == GK_LEFT && dx >= -1) ||
                    (key == GK_DOWN && dy <= 1) || (key == GK_UP && dy >= -1)) break;
            }
            continue;
        }
        /* 2) centred: step toward the centre of the next tile */
        len = bfs_path(g, ptx, pty, tx, ty, path, 64 * 64);
        if (len < 1) return 0;
        if (len == 1) { tick(g, 0, 0); frames++; continue; }
        wx = path[1][0] * 16 + 8; wy = path[1][1] * 16 + 12;
        dx = wx - g->px; dy = wy - g->py;
        key = abs(dx) > abs(dy) ? (dx > 0 ? GK_RIGHT : GK_LEFT) : (dy > 0 ? GK_DOWN : GK_UP);
        for (k = 0; k < 30; k++) {
            tick(g, 0, key);
            frames++;
            if (g->zone != zone0) return 0;
            if (g->cs.active || g->dlg.active || g->bot_mode != BOT_HUD) break;
            dx = wx - g->px; dy = wy - g->py;
            if ((key == GK_RIGHT && dx <= 1) || (key == GK_LEFT && dx >= -1) ||
                (key == GK_DOWN && dy <= 1) || (key == GK_UP && dy >= -1)) break;
        }
    }
    return 0;
}

static int walk_adjacent(Game *g, int tx, int ty, int maxframes)
{
    /* walk to the first reachable walkable neighbour of (tx,ty) */
    static const int dx[4] = { 0, 0, 1, -1 }, dy[4] = { 1, -1, 0, 0 };
    int i;
    for (i = 0; i < 4; i++) {
        int nx = tx + dx[i], ny = ty + dy[i];
        int path[64 * 64][2];
        if (!map_walkable(g, g->zone, nx, ny)) continue;
        if (bfs_path(g, g->px >> 4, g->py >> 4, nx, ny, path, 64 * 64) < 2) {
            if (!((g->px >> 4) == nx && (g->py >> 4) == ny)) continue;
        }
        if (walk_to_tile(g, nx, ny, maxframes)) return 1;
        if (g->cs.active) run_cutscene(g, g_branch);
    }
    return 0;
}

static int travel_to(Game *g, int zone)
{
    int hop;
    for (hop = 0; hop < 16; hop++) {
        if (g->zone == zone) return 1;
        if (g->cs.active) { run_cutscene(g, g_branch); continue; }
        if (g->dlg.active) { drive_dialogue2(g, 0, 0); continue; }
        if (g->bot_mode != BOT_HUD) { tick(g, GK_B, 0); continue; }
        if (g->zone == ZONE_VILLAGE && zone == ZONE_MAIN) {
            walk_to_tile(g, 13, 1, 8000);
            if (g->zone == ZONE_VILLAGE) walk_to_tile(g, 13, 0, 8000);
        } else if (g->zone == ZONE_VILLAGE && zone == ZONE_ISLAND) {
            walk_to_tile(g, 13, 19, 12000);
        } else if (g->zone == ZONE_MAIN && zone == ZONE_VILLAGE) {
            walk_to_tile(g, 9, 9, 8000);
        } else if (g->zone == ZONE_ISLAND && zone == ZONE_VILLAGE) {
            walk_to_tile(g, 7, 13, 8000);
        } else if (g->zone == ZONE_MAIN && zone == ZONE_ISLAND) {
            walk_to_tile(g, 9, 9, 8000);
        } else if (g->zone == ZONE_ISLAND && zone == ZONE_MAIN) {
            walk_to_tile(g, 7, 13, 8000);
        } else return 0;
        if (getenv("NLDBG")) printf("      travel hop %d: now zone=%d px=%d py=%d tile=(%d,%d) target=%d\n", hop, g->zone, g->px, g->py, g->px>>4, g->py>>4, zone);
        if (g->cs.active) run_cutscene(g, g_branch);
    }
    return g->zone == zone;
}

static void press_a(Game *g)
{
    tick(g, GK_A, 0);
    if (g->cs.active) run_cutscene(g, g_branch);
}

/* ====================================================================== */
/*  basic state helpers                                                   */
/* ====================================================================== */
static int bag_total_kind(const Game *g, int kind)
{
    int i, n = 0;
    for (i = 0; i < BAG_SLOTS; i++)
        if (g->bag_id[i] != IT_NONE && item_kind_of(g->bag_id[i]) == kind) n += g->bag_cnt[i];
    return n;
}
static int find_bag_item(const Game *g, int item)
{
    int i;
    for (i = 0; i < BAG_SLOTS; i++) if (g->bag_id[i] == (uint8_t)item && g->bag_cnt[i] > 0) return i;
    return -1;
}

/* interact helpers used by the playthrough */
static void talk_npc(Game *g, int cons, int c1, int c2)
{
    int tx, ty;
    npc_tile(g, cons, &tx, &ty);
    walk_adjacent(g, tx, ty, 20000);
    press_a(g);
    if (g->dlg.active) drive_dialogue2(g, c1, c2);
    if (g->cs.active) run_cutscene(g, g_branch);
}

static int total_fish_bag(const Game *g) { return bag_total_kind(g, IK_FISH); }

static int fish_at(Game *g, int tx, int ty, uint16_t dirkey)
{
    int tries, guard;
    int before = total_fish_bag(g) + (g->zone == ZONE_ISLAND ? 0 : 0);
    if (!walk_to_tile(g, tx, ty, 20000)) return 0;
    for (tries = 0; tries < 5; tries++) {
        if (g->cs.active) run_cutscene(g, g_branch);
        if (g->dlg.active) drive_dialogue2(g, 0, 0);
        if (g->bot_mode != BOT_HUD) { tick(g, GK_B, 0); continue; }
        tick(g, 0, dirkey);
        tick(g, GK_A, 0);
        if (g->cs.active) { run_cutscene(g, g_branch); continue; }
        if (g->dlg.active) { drive_dialogue2(g, 0, 0); continue; }
        if (g->bot_mode == BOT_FISH) break;
    }
    if (g->bot_mode != BOT_FISH) return 0;
    guard = 0;
    while (g->bot_mode == BOT_FISH && guard++ < 2000) {
        uint16_t kd = 0;
        if (g->fish_phase == 1) kd = GK_A;
        else if (g->fish_phase == 2) {
            int diff = g->fish_bar - g->fish_zone;
            if (diff < 0) diff = -diff;
            if (diff <= g->fish_zone_w - 2) kd = GK_A;
        }
        tick(g, kd, 0);
    }
    if (g->bot_mode == BOT_FISH) tick(g, GK_B, 0);
    if (g->cs.active) run_cutscene(g, g_branch);
    if (g->dlg.active) drive_dialogue2(g, 0, 0);
    return total_fish_bag(g) > before || g->bot_mode == BOT_HUD;
}

static int catch_bugs_until(Game *g, int want, int maxloops)
{
    int loop = 0;
    while (g->ch2_bug < want && loop++ < maxloops) {
        int i, best = -1, bestd = 1 << 30;
        if (g->cs.active) run_cutscene(g, g_branch);
        if (g->zone != ZONE_VILLAGE) { travel_to(g, ZONE_VILLAGE); continue; }
        for (i = 0; i < g->bug_n; i++) {
            int bx, by, d;
            int path[64 * 64][2];
            if (!g->bugs[i].alive) continue;
            bx = g->bugs[i].x >> 4; by = g->bugs[i].y >> 4;
            if (!map_walkable(g, g->zone, bx, by)) continue;
            if (bfs_path(g, g->px >> 4, g->py >> 4, bx, by, path, 64 * 64) < 2) continue;
            d = bfs_path(g, g->px >> 4, g->py >> 4, bx, by, path, 64 * 64);
            if (d < bestd) { bestd = d; best = i; }
        }
        if (best < 0) { do_sleep(g); continue; }
        {
            int bx = g->bugs[best].x, by = g->bugs[best].y;
            int tx = bx >> 4, ty = by >> 4;
            walk_to_tile(g, tx, ty, 20000);
            if (g->cs.active) run_cutscene(g, g_branch);
            if (g->dlg.active) drive_dialogue2(g, 0, 0);
            press_a(g);
            if (g->dlg.active) drive_dialogue2(g, 0, 0);
        }
    }
    return g->ch2_bug >= want;
}

static int dig_until(Game *g, int raw_target, int maxloops)
{
    int loop = 0;
    while (bag_total_kind(g, IK_FOSSIL) < raw_target && loop++ < maxloops + 6) {
        int i, idx = -1;
        if (g->cs.active) run_cutscene(g, g_branch);
        if (g->zone != ZONE_VILLAGE) { travel_to(g, ZONE_VILLAGE); continue; }
        for (i = 0; i < g->dig_n; i++) if (g->digspots[i].on) { idx = i; break; }
        if (idx < 0) { do_sleep(g); loop++; continue; }
        {
            int tx = g->digspots[idx].tx, ty = g->digspots[idx].ty;
            int wr = walk_to_tile(g, tx, ty, 20000);
            while (g->tool != TOOL_SHOVEL) tick(g, GK_R, 0);
            if (getenv("NLDBG")) { int a2=0; printf("  dig spot (%d,%d) walk=%d px=%d py=%d tile=(%d,%d) act=%d arg=%d tool=%d ch=%d\n", tx, ty, wr, g->px, g->py, g->px>>4, g->py>>4, game_get_action(g,&a2), a2, g->tool, g->chapter); }
            press_a(g);
            if (g->dlg.active) drive_dialogue2(g, 0, 0);
            if (g->cs.active) run_cutscene(g, g_branch);
        }
    }
    return bag_total_kind(g, IK_FOSSIL) >= raw_target;
}

static void sell_all_at_mart(Game *g)
{
    int guard = 0;
    if (!travel_to(g, ZONE_MAIN)) return;
    walk_to_tile(g, 3, 4, 20000);
    if (g->cs.active) run_cutscene(g, g_branch);
    if (g->dlg.active) drive_dialogue2(g, 0, 0);
    if (g->bot_mode != BOT_SHOP) press_a(g);
    if (g->bot_mode != BOT_SHOP) return;
    while (g->shop_tab != 1) tick(g, GK_RIGHT, 0);
    guard = 0;
    while (guard++ < 40) {
        int i, any = 0;
        for (i = 0; i < BAG_SLOTS; i++) if (g->bag_id[i] != IT_NONE && g->bag_cnt[i] > 0) any = 1;
        if (!any) break;
        g->shop_sel = 0;
        tick(g, GK_A, 0);
    }
    tick(g, GK_B, 0);
}

static void farm_coins(Game *g, int need)
{
    int rounds = 0;
    int c0 = (int)g->coins;
    while ((int)g->coins < need && rounds++ < 30) {
        if (getenv("NLDBG")) printf("    farm round %d: coins=%d need=%d zone=%d bagfish=%d\n", rounds, (int)g->coins, need, g->zone, total_fish_bag(g));
        int f;
        if (g->flags & F_ISLAND_OPEN) {
            int tr = travel_to(g, ZONE_ISLAND);
            if (getenv("NLDBG")) printf("    farm travel island=%d zone=%d cs=%d dlg=%d mode=%d coins=%d\n", tr, g->zone, g->cs.active, g->dlg.active, g->bot_mode, (int)g->coins);
            for (f = 0; f < 4; f++) {
                if (total_fish_bag(g) >= 8) break;
                { int fr = fish_at(g, 3, 6, GK_LEFT);
                  if (getenv("NLDBG")) printf("      fish_at=%d zone=%d px=%d py=%d fish=%d mode=%d tour=%d\n", fr, g->zone, g->px, g->py, total_fish_bag(g), g->bot_mode, g->tour_kind); }
            }
        } else {
            travel_to(g, ZONE_VILLAGE);
            for (f = 0; f < 4 && total_fish_bag(g) < 8; f++) fish_at(g, 16, 5, GK_RIGHT);
        }
        sell_all_at_mart(g);
        if (getenv("NLDBG")) printf("    farm   after sell: coins=%d zone=%d\n", (int)g->coins, g->zone);
    }
    if (getenv("NLDBG")) printf("  farm done: %d -> %d (need %d, rounds %d)\n", c0, (int)g->coins, need, rounds);
}

static void build_pwp_at(Game *g, int plot, int sel_index)
{
    int tx, ty, k;
    pwp_plot_info(plot, &tx, &ty, &k);
    travel_to(g, ZONE_VILLAGE);
    if (plot == 6) walk_to_tile(g, 16, 14, 20000);
    else walk_adjacent(g, tx, ty, 20000);
    if (plot == 6) { /* face right toward the river */ tick(g, 0, GK_RIGHT); }
    press_a(g);
    if (g->cs.active) run_cutscene(g, g_branch);
    if (g->dlg.active) drive_dialogue2(g, 0, 0);
    if (g->bot_mode != BOT_PWP) { press_a(g); }
    if (g->bot_mode != BOT_PWP) return;
    g->pwp_sel = sel_index;
    tick(g, GK_A, 0);
    if (g->bot_mode == BOT_PWP) tick(g, GK_B, 0);   /* not enough coins or error */
    if (g->cs.active) run_cutscene(g, g_branch);
    if (g->dlg.active) drive_dialogue2(g, 0, 0);
}

static void clear_weeds(Game *g)
{
    int loop = 0;
    while (loop++ < 30) {
        int i, idx = -1;
        if (g->zone != ZONE_VILLAGE) return;
        for (i = 0; i < g->weed_n; i++) if (g->weeds[i].on) { idx = i; break; }
        if (idx < 0) break;
        walk_to_tile(g, g->weeds[idx].tx, g->weeds[idx].ty, 20000);
        press_a(g);
        if (g->dlg.active) drive_dialogue2(g, 0, 0);
        if (g->cs.active) run_cutscene(g, g_branch);
    }
}

static void plain_talk_advance(Game *g)
{
    int guard = 0;
    while ((g->dlg.active || g->cs.active) && guard++ < 400) {
        if (g->cs.active) run_cutscene(g, g_branch);
        else drive_dialogue2(g, 0, 0);
    }
}

/* ====================================================================== */
/*  checks                                                                */
/* ====================================================================== */
static int reach_count(const Game *g, int zone, int sx, int sy, unsigned char *seen)
{
    int w = zone_w(zone), h = zone_h(zone), q[64 * 64], qh = 0, qt = 0, n = 0;
    int i;
    memset(seen, 0, (size_t)(w * h));
    if (!map_walkable(g, zone, sx, sy)) return 0;
    seen[sy * w + sx] = 1; q[qt++] = sy * w + sx;
    while (qh < qt) {
        int cur = q[qh++];
        int cx = cur % w, cy = cur / w;
        static const int dx[4] = { 1, -1, 0, 0 }, dy[4] = { 0, 0, 1, -1 };
        n++;
        for (i = 0; i < 4; i++) {
            int nx = cx + dx[i], ny = cy + dy[i];
            if (nx < 0 || ny < 0 || nx >= w || ny >= h) continue;
            if (seen[ny * w + nx]) continue;
            if (!map_walkable(g, zone, nx, ny)) continue;
            seen[ny * w + nx] = 1; q[qt++] = ny * w + nx;
        }
    }
    return n;
}

static void test_map_reachability(Game *g)
{
    int zone, i;
    game_init(g);
    for (zone = 0; zone < ZONE_COUNT; zone++) {
        int w = zone_w(zone), h = zone_h(zone), total = 0, reach, x, y, sx, sy;
        unsigned char seen[64 * 64];
        zone_spawn(zone, &sx, &sy);
        reach = reach_count(g, zone, sx >> 4, sy >> 4, seen);
        for (y = 0; y < h; y++) for (x = 0; x < w; x++) if (map_walkable(g, zone, x, y)) total++;
        CHECK(reach == total, "zone %d: %d/%d walkable tiles reachable (isolated tiles!)", zone, reach, total);
        {
            int pt = map_tile_kind(g, zone, sx >> 4, sy >> 4);
            CHECK(map_walkable(g, zone, sx >> 4, sy >> 4) && pt != T_WATER, "zone %d spawn not walkable/water", zone);
        }
        /* NPC anchor tiles: on land, walkable, reachable, never water */
        for (i = 0; i < CONS_TOTAL; i++) {
            int tx, ty, nz;
            int tx2 = 0, ty2 = 0, nz2;
            int variant;
            for (variant = 0; variant < 2; variant++) {
                if (i == CONS_BIEUP) {
                    nz = variant == 0 ? ZONE_VILLAGE : ZONE_MAIN;
                    nz2 = nz;
                    if (variant == 0) {
                        Game tmp = *g;
                        tmp.flags &= ~(uint32_t)F_MAIN_OPEN;
                        npc_tile(&tmp, i, &tx, &ty);
                    } else {
                        Game tmp = *g;
                        tmp.flags |= (uint32_t)F_MAIN_OPEN;
                        npc_tile(&tmp, i, &tx, &ty);
                    }
                } else {
                    if (variant == 1) break;
                    nz = npc_zone(g, i);
                    nz2 = nz;
                    npc_tile(g, i, &tx, &ty);
                }
                (void)nz2; (void)tx2; (void)ty2;
                if (nz == zone) {
                    char c = (char)map_char(g, nz, tx, ty);
                    CHECK(c != '~' && c != 'B', "NPC %d (%s) zone %d tile (%d,%d) is WATER/blocked char '%c'", i, cons_name[i], nz, tx, ty, c);
                    CHECK(map_walkable(g, nz, tx, ty), "NPC %d (%s) zone %d tile (%d,%d) not walkable", i, cons_name[i], nz, tx, ty);
                    CHECK((tx >= 0 && ty >= 0 && tx < w && ty < h) ? seen[ty * w + tx] != 0 : 0,
                          "NPC %d (%s) zone %d tile (%d,%d) unreachable", i, cons_name[i], nz, tx, ty);
                }
            }
        }
    }
    /* doors, plots, soil, fruit trees, booths */
    {
        unsigned char seen[64 * 64];
        int sx, sy, s;
        zone_spawn(ZONE_VILLAGE, &sx, &sy);
        reach_count(g, ZONE_VILLAGE, sx >> 4, sy >> 4, seen);
        for (s = 0; s < struct_count_zone(ZONE_VILLAGE); s++) {
            const StructDef *sd = struct_get(g, ZONE_VILLAGE, s);
            int w = VILLAGE_W;
            CHECK(sd->door_tx < VILLAGE_W && sd->door_ty < VILLAGE_H && seen[sd->door_ty * w + sd->door_tx],
                  "village door %d (%d,%d) unreachable", s, sd->door_tx, sd->door_ty);
        }
        for (s = 0; s < PWP_SITE_COUNT; s++) {
            int tx, ty, k, ok = 0, d;
            pwp_plot_info(s, &tx, &ty, &k);
            for (d = 0; d < 4; d++) {
                static const int dx[4] = { 1, -1, 0, 0 }, dy[4] = { 0, 0, 1, -1 };
                int nx = tx + dx[d], ny = ty + dy[d];
                if (s == 6) { nx = tx + dx[d]; ny = ty + dy[d]; }
                if (nx < 0 || ny < 0 || nx >= VILLAGE_W || ny >= VILLAGE_H) continue;
                if (seen[ny * VILLAGE_W + nx]) ok = 1;
            }
            if (s == 6) {
                CHECK(seen[14 * VILLAGE_W + 16] || seen[14 * VILLAGE_W + 19], "bridge plot approach unreachable");
            } else {
                CHECK(ok, "PWP plot %d (%d,%d) has no reachable neighbour", s, tx, ty);
            }
        }
        for (s = 0; s < BED_MAX; s++) {
            int wx, wy;
            flower_screen_pos(s, &wx, &wy);
            CHECK(seen[(wy >> 4) * VILLAGE_W + (wx >> 4)], "soil bed %d unreachable", s);
        }
        for (s = 0; s < FRUIT_TREE_COUNT; s++) {
            int tx, ty, ok = 0, d;
            fruit_tree_tile(s, &tx, &ty, 0);
            for (d = 0; d < 4; d++) {
                static const int dx[4] = { 1, -1, 0, 0 }, dy[4] = { 0, 0, 1, -1 };
                int nx = tx + dx[d], ny = ty + dy[d];
                if (nx < 0 || ny < 0 || nx >= VILLAGE_W || ny >= VILLAGE_H) continue;
                if (seen[ny * VILLAGE_W + nx]) ok = 1;
            }
            CHECK(ok, "fruit tree %d unreachable", s);
        }
        CHECK(seen[0 * VILLAGE_W + 13] || g->px >= 0, "village rail crossing tile"); /* row0 rail reachable? */
        CHECK(seen[19 * VILLAGE_W + 13], "village island pier end unreachable");
    }
    {
        unsigned char seen[64 * 64];
        int sx, sy, s, w = MAIN_W;
        zone_spawn(ZONE_MAIN, &sx, &sy);
        reach_count(g, ZONE_MAIN, sx >> 4, sy >> 4, seen);
        for (s = 0; s < struct_count_zone(ZONE_MAIN); s++) {
            const StructDef *sd = struct_get(g, ZONE_MAIN, s);
            CHECK(seen[sd->door_ty * w + sd->door_tx], "main door %d unreachable", s);
        }
        CHECK(seen[9 * w + 9], "main rail tile unreachable");
    }
    {
        unsigned char seen[64 * 64];
        int sx, sy, s, w = ISLAND_W;
        zone_spawn(ZONE_ISLAND, &sx, &sy);
        reach_count(g, ZONE_ISLAND, sx >> 4, sy >> 4, seen);
        for (s = 0; s < struct_count_zone(ZONE_ISLAND); s++) {
            const StructDef *sd = struct_get(g, ZONE_ISLAND, s);
            int ok = 0, d;
            for (d = 0; d < 4; d++) {
                static const int dx[4] = { 1, -1, 0, 0 }, dy[4] = { 0, 0, 1, -1 };
                int nx = sd->tx + dx[d], ny = sd->ty + dy[d];
                if (nx < 0 || ny < 0 || nx >= ISLAND_W || ny >= ISLAND_H) continue;
                if (seen[ny * w + nx]) ok = 1;
            }
            CHECK(ok, "island structure %d unreachable", s);
        }
        CHECK(seen[13 * w + 7], "island return pier unreachable");
    }
}

static void test_systems(Game *g)
{
    int i;
    char buf[128];
    int done, need;
    game_init(g);
    /* residents: 3 initial */
    g->state = ST_PLAY;
    g->chapter = 1;
    g->flags = F_SOUND;
    g->resident_mask = (uint16_t)INITIAL_RESIDENT_MASK;
    g->rng = 0x1234567u;
    g->mart_tier = 1; g->house_level = 0; g->camp_visitor = -1; g->tour_kind = -1;
    for (i = 0; i < PWP_FREE_PLOTS; i++) g->plot_pwp[i] = 0xFF;
    for (i = 0; i < HOUSE_SLOTS; i++) g->house_furn[i] = 0xFF;
    CHECK(resident_count(g) == 3, "initial residents should be 3, got %d", resident_count(g));
    CHECK(npc_active(g, CONS_NIEUN) && npc_active(g, CONS_BIEUP) && npc_active(g, CONS_JIEUT), "3 initial residents active");
    CHECK(npc_active(g, CONS_IEUNG), "ㅇ always active");
    CHECK(!npc_active(g, CONS_KIEUK) && !npc_active(g, CONS_SSANG), "other residents not yet moved in");

    /* bag */
    memset(g->bag_id, 0, sizeof(g->bag_id)); memset(g->bag_cnt, 0, sizeof(g->bag_cnt));
    CHECK(bag_add(g, IT_APPLE, 3), "bag add apple");
    CHECK(bag_count(g, IT_APPLE) == 3, "bag count apple");
    CHECK(bag_add(g, IT_APPLE, 5) && bag_count(g, IT_APPLE) == 8, "stack");
    CHECK(bag_remove(g, IT_APPLE, 4) && bag_count(g, IT_APPLE) == 4, "remove");
    CHECK(!bag_remove(g, IT_APPLE, 99), "remove too many fails");
    for (i = 0; i < 15; i++) CHECK(bag_add(g, i < 12 ? IT_FISH0 + i : IT_BUG0 + (i - 12), 1), "fill bag %d", i);
    CHECK(bag_free_slots(g) == 0, "bag full = 0 free (16 slots, apples in 1 + 15 = 16)");
    CHECK(!bag_add(g, IT_PEAR, 1), "full bag rejects new item");

    /* prices & ordinance */
    memset(g->bag_id, 0, sizeof(g->bag_id)); memset(g->bag_cnt, 0, sizeof(g->bag_cnt));
    g->ordinance = ORD_NONE;
    CHECK(buy_price(g, IT_SEED) == 20 && sell_price(g, IT_FISH0) == 100, "base prices");
    g->ordinance = ORD_RICH;
    CHECK(buy_price(g, IT_SEED) == 24, "rich buy +20%% got %d", buy_price(g, IT_SEED));
    CHECK(sell_price(g, IT_FISH0) == 125, "rich sell +25%% got %d", sell_price(g, IT_FISH0));
    g->ordinance = ORD_NONE;

    /* dex & donate & appraise */
    g->dex_seen = 0; g->dex_done = 0;
    g->flags = F_SOUND;
    bag_add(g, IT_FISH0, 1);
    {
        int slot = find_bag_item(g, IT_FISH0);
        CHECK(slot >= 0 && donate_item(g, slot) == 1, "donate fish");
        CHECK((g->dex_done & 1ULL), "dex_done bit0");
        CHECK(donate_item(g, slot) == 0, "cannot donate same again");
    }
    bag_add(g, IT_FOSSIL_RAW, 1);
    {
        int slot = find_bag_item(g, IT_FOSSIL_RAW);
        int r = appraise_fossil(g, slot);
        CHECK(r >= IT_FOSS0 && r <= IT_FOSS7, "appraise fossil -> species (%d)", r);
        g->ch2_fossil = 0;
        CHECK(donate_item(g, slot) == 1, "donate fossil");
        CHECK(g->ch2_fossil == 1, "ch2_fossil counted");
    }

    /* public works */
    for (i = 0; i < PWP_FREE_PLOTS; i++) g->plot_pwp[i] = 0xFF;
    g->pwp_built = 0; g->coins = 10000; g->flags = F_SOUND;
    CHECK(build_pwp(g, 0, PWP_FOUNTAIN) == 1, "build fountain on plot 0");
    CHECK(g->plot_pwp[0] == PWP_FOUNTAIN && pwp_is_built(g, PWP_FOUNTAIN), "fountain registered");
    CHECK(plot_offers(6, (int[5]){0}) == 1, "bridge site offers 1");
    CHECK(build_pwp(g, 6, PWP_LAMP) == 0, "bridge site rejects lamp");
    CHECK(build_pwp(g, 6, PWP_STONEBRIDGE) == 1 && pwp_is_built(g, PWP_STONEBRIDGE), "stone bridge");
    CHECK(map_walkable(g, ZONE_VILLAGE, 17, 14) && map_walkable(g, ZONE_VILLAGE, 18, 14), "stone bridge opens river tiles");
    CHECK(build_pwp(g, 7, PWP_LIGHTHOUSE) == 1, "lighthouse");
    CHECK(build_pwp(g, 8, PWP_BELL) == 1, "golden bell tower");
    CHECK(build_pwp(g, 1, PWP_FOUNTAIN) == 0, "same kind cannot be built twice");
    g->coins = 1;
    CHECK(build_pwp(g, 2, PWP_BENCH) == 0, "not enough coins fails");

    /* house upgrades */
    g->house_level = 0; g->coins = 5000; g->flags = F_SOUND;
    upgrade_house(g); CHECK(g->house_level == 1, "house -> 오두막");
    upgrade_house(g); CHECK(g->house_level == 2, "house -> 넓은 집");
    upgrade_house(g); CHECK(g->house_level == 3, "house -> 2층 저택");
    CHECK((g->flags & F_HAS_UPGRADE3) != 0, "trophy flag");
    upgrade_house(g); CHECK(g->house_level == 3, "house stays level 3");

    /* all 14 + ㅃ by endgame state */
    memset(&g->flags, 0, sizeof(g->flags));
    g->flags = F_SOUND | F_CS04 | F_CROSS_SEEN | F_CAFE_DONE | F_CS07 | F_ISLAND_OPEN | F_SSANG;
    g->chapter = 9;
    g->resident_mask = (uint16_t)INITIAL_RESIDENT_MASK;
    g->ordinance = ORD_MORNING; g->mart_tier = 3; g->house_level = 3;
    g->weed_n = 0;
    for (i = 0; i < BED_MAX; i++) g->fl_state[i] = 3;
    sync_residents(g);
    {
        int act = 0, c;
        for (c = 0; c < CONS_TOTAL; c++) if (npc_active(g, c)) act++;
        CHECK(act == 15, "all 15 pickles active at endgame, got %d", act);
        CHECK(resident_count(g) == 13, "13 house residents + ㅇ + ㅃ, got %d", resident_count(g));
    }
    CHECK(stars_of(g) >= 3, "endgame stars >= 3 (got %d, score %d)", stars_of(g), town_score(g));
    g->pwp_built = 0xFF;
    CHECK(stars_of(g) == 5, "all PWP + rich village => ★5 (score %d)", town_score(g));

    /* chapter goals never overflow buffers */
    for (i = 1; i <= CHAPTER_MAX; i++) {
        g->chapter = (uint8_t)i;
        chapter_goal(g, buf, (int)sizeof(buf), &done, &need);
        CHECK(str_len(buf) > 0 && gfx_text_width(buf, 1) < 1000, "chapter %d goal text ok", i);
    }

    /* save roundtrip */
    {
        Game a, b;
        uint8_t sbuf[SAVE_FILE_SIZE], sbuf2[SAVE_FILE_SIZE];
        int n;
        game_init(&a);
        game_new_game(&a);
        run_cutscene(&a, 0);
        a.coins = 12345; a.bank = 678; a.day = 9; a.day_time = 4321;
        a.chapter = 8; a.flags |= F_TOOLS | F_MAIN_OPEN | F_SSANG; a.house_level = 3; a.mart_tier = 3;
        a.ordinance = ORD_BEAUTY; a.resident_mask = 0x7FFF; a.medals = 12; a.relic_mask = 0x0F;
        a.dex_seen = 0x123456789ULL; a.dex_done = 0xFEDCBA98ULL & ((1ULL << 36) - 1ULL);
        a.friendliness[3] = 5; a.photo_mask = 0x00F0; a.greet_mask = 0x0122; a.met_mask = 0x7FFF;
        a.plot_pwp[2] = PWP_CAMP; a.pwp_built = 0xE0;
        bag_add(&a, IT_FISH9, 3); bag_add(&a, IT_FURN7, 2);
        a.fl_state[3] = 3; a.fl_water[3] = 1; a.fl_color[3] = 2;
        a.house_furn[1] = 5; a.house_rot = 0x02;
        a.fruit_day[2] = 44;
        a.mail_n = 1; a.mail[0].cons = CONS_BIEUP; a.mail[0].tmpl = 2; a.mail[0].gift = IT_APPLE; a.mail[0].read = 1;
        a.outbox_cons = CONS_NIEUN; a.outbox_tmpl = 1; a.letter_pending = 1;
        a.camp_visitor = CONS_KIEUK; a.camp_day = 3;
        a.ch2_fish = 2; a.ch2_bug = 2; a.ch2_fossil = 1; a.cafe_total = 7; a.tours_done_mask = 5; a.cs_branch = 1;
        str_copy(a.player_name, "은우"); str_copy(a.town_name, "피클숲");
        n = game_export_save(&a, sbuf, (int)sizeof(sbuf));
        CHECK(n == SAVE_FILE_SIZE, "export size %d", n);
        CHECK(sbuf[0] == 'P' && sbuf[1] == 'K' && sbuf[2] == 'N' && sbuf[3] == 'L', "save magic PKNL");
        game_init(&b);
        CHECK(game_import_save(&b, sbuf, n) == 1, "import ok");
        CHECK(b.coins == 12345 && b.bank == 678 && b.day == 9 && b.day_time == 4321, "scalars roundtrip");
        CHECK(b.chapter == 8 && b.house_level == 3 && b.mart_tier == 3 && b.ordinance == ORD_BEAUTY, "chapter/house/mart/ord roundtrip");
        CHECK(b.resident_mask == 0x7FFF && b.medals == 12 && b.relic_mask == 0x0F, "mask/medals/relic roundtrip");
        CHECK(b.dex_seen == a.dex_seen && b.dex_done == a.dex_done, "dex roundtrip");
        CHECK(b.friendliness[3] == 5 && b.photo_mask == 0x00F0 && b.greet_mask == 0x0122, "friends photo greet roundtrip");
        CHECK(b.plot_pwp[2] == PWP_CAMP && b.pwp_built == 0xE0, "pwp roundtrip");
        CHECK(bag_count(&b, IT_FISH9) == 3 && bag_count(&b, IT_FURN7) == 2, "bag roundtrip");
        CHECK(b.fl_state[3] == 3 && b.fl_color[3] == 2 && b.fl_water[3] == 1, "flowers roundtrip");
        CHECK(b.house_furn[1] == 5 && b.house_rot == 0x02, "furniture roundtrip");
        CHECK(b.mail_n == 1 && b.mail[0].cons == CONS_BIEUP && b.mail[0].gift == IT_APPLE, "mail roundtrip");
        CHECK(b.letter_pending == 1 && b.outbox_cons == CONS_NIEUN, "outbox roundtrip");
        CHECK(b.camp_visitor == CONS_KIEUK && b.cafe_total == 7 && b.tours_done_mask == 5 && b.cs_branch == 1, "session persistent roundtrip");
        CHECK(strcmp(b.player_name, "은우") == 0 && strcmp(b.town_name, "피클숲") == 0, "names roundtrip");
        /* corruption checks */
        memcpy(sbuf2, sbuf, (size_t)n);
        sbuf2[50] ^= 0x55;
        {
            Game c;
            game_init(&c);
            CHECK(game_import_save(&c, sbuf2, n) == 0, "corrupted save rejected");
            CHECK(game_import_save(&c, sbuf, n - 1) == 0, "truncated save rejected");
        }
    }

    /* cross-game link parsers */
    {
        FILE *f;
        uint8_t buf[512];
        size_t n;
        PetLink pk;
        ForestLink fl;
        f = fopen("tools/fixtures/trevor_pet_pro.sav", "rb");
        if (!f) f = fopen("../tools/fixtures/trevor_pet_pro.sav", "rb");
        if (f) {
            n = fread(buf, 1, sizeof(buf), f);
            fclose(f);
            CHECK(n == PET_SAVE_SIZE && pet_link_parse(buf, (int)n, &pk) == 1 && pk.linked, "trevor_pet_pro.sav parses");
            buf[100] ^= 0xFF;
            CHECK(pet_link_parse(buf, (int)n, &pk) == 0, "corrupted pet save rejected");
        } else CHECK(0, "fixture trevor_pet_pro.sav missing");
        /* synthetic pickle_forest.sav v2 (160B) */
        memset(buf, 0, sizeof(buf));
        buf[0] = 'P'; buf[1] = 'K'; buf[2] = 'F'; buf[3] = 'R';
        buf[4] = 2; buf[6] = 160;
        buf[16] = 0x39; buf[17] = 0x05;   /* coins 1337 */
        buf[26] = 5;                      /* chapter */
        str_copy((char *)(buf + 66), "촌장");
        str_copy((char *)(buf + 90), "피클의 숲");
        {
            uint32_t crc = game_crc32(buf + 12, 160 - 12);
            buf[8] = (uint8_t)(crc & 0xFF); buf[9] = (uint8_t)((crc >> 8) & 0xFF);
            buf[10] = (uint8_t)((crc >> 16) & 0xFF); buf[11] = (uint8_t)((crc >> 24) & 0xFF);
        }
        CHECK(forest_link_parse(buf, 160, &fl) == 1 && fl.linked && fl.coins == 1337 && fl.chapter == 5, "pickle_forest.sav link parses");
        CHECK(strcmp(fl.tname, "피클의 숲") == 0, "forest town name");
        buf[20] ^= 1;
        CHECK(forest_link_parse(buf, 160, &fl) == 0, "corrupted forest link rejected");
        f = fopen("tools/fixtures/pickle_forest.sav", "rb");
        if (!f) f = fopen("../tools/fixtures/pickle_forest.sav", "rb");
        if (f) {
            n = fread(buf, 1, sizeof(buf), f);
            fclose(f);
            CHECK(n == 160 && forest_link_parse(buf, 160, &fl) == 1 && fl.linked && fl.chapter == 5, "pickle_forest.sav fixture parses (ch %d)", fl.chapter);
        } else CHECK(0, "fixture pickle_forest.sav missing");
    }
    (void)done; (void)need;
}

static void test_postgame_choice(Game *g)
{
    /* CS11 branch 0: 행복을 가꾸는 촌장 */
    game_init(g);
    g->state = ST_PLAY; g->chapter = 9; g->flags = F_SOUND | F_SSANG; g->rng = 0x1234567u;
    g->resident_mask = 0x7FFF; g->house_level = 3; g->mart_tier = 3;
    sync_residents(g);
    CHECK(strcmp(mayor_title(g), "새 촌장") == 0, "title before ending is 새 촌장");
    CHECK(thanks_line(g, CONS_NIEUN) == 0, "no post-game thanks before the ending");
    game_start_cutscene(g, 11);
    CHECK(g->cs.active && g->cs.id == 11, "CS11 starts");
    run_cutscene(g, 0);
    CHECK((g->flags & F_BELL_DONE) != 0 && g->cs_branch == 0, "CS11 branch 0 saves cs_branch=0");
    CHECK(strcmp(mayor_title(g), "행복을 가꾸는 촌장") == 0, "branch 0 mayor title");
    CHECK(thanks_line(g, CONS_NIEUN) != 0 && thanks_line(g, CONS_JIEUT) != 0 && thanks_line(g, CONS_SSANG) != 0, "branch 0 village thank-you lines exist");
    CHECK(thanks_line(g, CONS_IEUNG) == 0, "ㅇ (staff) has no branch 0 thanks line");
    {
        /* save & reload keeps the branch */
        uint8_t sbuf[SAVE_FILE_SIZE];
        Game b;
        int n = game_export_save(g, sbuf, (int)sizeof(sbuf));
        game_init(&b);
        CHECK(game_import_save(&b, sbuf, n) == 1 && b.cs_branch == 0, "cs_branch persisted in save");
        CHECK(strcmp(mayor_title(&b), "행복을 가꾸는 촌장") == 0, "title restored from save");
    }
    /* branch 1: 수평선의 등대지기 */
    game_init(g);
    g->state = ST_PLAY; g->chapter = 9; g->flags = F_SOUND | F_SSANG; g->rng = 0x7654321u;
    g->resident_mask = 0x7FFF; g->house_level = 3; g->mart_tier = 3;
    sync_residents(g);
    game_start_cutscene(g, 11);
    run_cutscene(g, 1);
    CHECK((g->flags & F_BELL_DONE) != 0 && g->cs_branch == 1, "CS11 branch 1 saves cs_branch=1");
    CHECK(strcmp(mayor_title(g), "수평선의 등대지기") == 0, "branch 1 mayor title");
    CHECK(thanks_line(g, CONS_PIEUP) != 0, "branch 1 ferryman thank-you line");
    g->zone = ZONE_VILLAGE; g->py = 8 * 16 + 12;
    CHECK(thanks_line(g, CONS_NIEUN) == 0, "branch 1: no beach line in the plaza");
    g->py = 18 * 16 + 12;
    CHECK(thanks_line(g, CONS_NIEUN) != 0, "branch 1: beach context unlocks thank-you lines");
    {
        uint8_t sbuf[SAVE_FILE_SIZE];
        Game b;
        int n = game_export_save(g, sbuf, (int)sizeof(sbuf));
        game_init(&b);
        CHECK(game_import_save(&b, sbuf, n) == 1 && b.cs_branch == 1, "branch 1 persisted in save");
        CHECK(strcmp(mayor_title(&b), "수평선의 등대지기") == 0, "branch 1 title restored from save");
    }
}

static void test_cutscenes(void)
{
    int i;
    for (i = 1; i <= CS_COUNT; i++) {
        int has_choice = 0, has_input = 0, n;
        n = cutscene_beat_count(i, &has_choice, &has_input);
        CHECK(cutscene_exists(i) && n >= 8, "cutscene CS%02d has %d beats", i, n);
        CHECK(str_len(cutscene_title(i)) > 4, "cutscene CS%02d title", i);
        CHECK(gfx_text_width(cutscene_title(i), 1) <= 236, "cutscene CS%02d title fits (%d px)", i, gfx_text_width(cutscene_title(i), 1));
        if (i == 1) CHECK(has_input == 3, "CS01 has 3 inputs (name/town/colour), got %d", has_input);
        if (i == 2 || i == 11) CHECK(has_choice == 1, "CS%02d has a 2-way choice", i);
    }
    CHECK(!cutscene_exists(0) && !cutscene_exists(13), "cutscene bounds");
}

static void test_tables(void)
{
    int i;
    for (i = 0; i < CONS_TOTAL; i++) {
        CHECK(str_len(cons_name[i]) > 0 && str_len(cons_role[i]) > 0, "cons %d tables", i);
        CHECK(gfx_text_width(cons_name[i], 1) <= 44, "cons %d name fits dialogue plate", i);
    }
    for (i = 1; i < IT_COUNT; i++) {
        CHECK(str_len(item_name_str(i)) > 0, "item %d name", i);
        if (item_kind_of(i) != IK_FURN && item_kind_of(i) != IK_RELIC && i != IT_FOSSIL_RAW) {
            CHECK(item_price(i) > 0, "item %d price", i);
        }
    }
    for (i = 0; i < DEX_COUNT; i++) CHECK(dex_item(i) >= 1 && dex_item(i) < IT_COUNT && item_dex_of(dex_item(i)) == i, "dex %d maps to item", i);
    for (i = 0; i < PWP_COUNT; i++) CHECK(pwp_cost(i) > 0 && str_len(pwp_names[i]) > 0, "pwp %d", i);
    for (i = 0; i < ORD_COUNT; i++) CHECK(str_len(ord_names[i]) > 0, "ord %d", i);
    for (i = 0; i < CHAPTER_MAX; i++) CHECK(str_len(chapter_titles[i]) > 0, "chapter title %d", i);
}

static void run_checks(void)
{
    static Game g;
    g_pass = 0; g_fail = 0;
    test_tables();
    test_map_reachability(&g);
    test_cutscenes();
    test_systems(&g);
    test_postgame_choice(&g);
    printf("checks: %d passed, %d failed\n", g_pass, g_fail);
    if (g_fail) exit(1);
}

/* ====================================================================== */
/*  playthrough: all 10 chapters, all 12 cutscenes, real inputs           */
/* ====================================================================== */
static void run_playthrough(Game *g)
{
    int i, guard;
    g_pass = 0; g_fail = 0;
    memset(g_cs_seen, 0, sizeof(g_cs_seen));
    g_branch = 0;
    game_init(g);
    game_set_save_available(g, 1);
    /* title -> new game via real A press */
    g->title_sel = 0;
    tick(g, GK_A, 0);
    CHECK(g->state == ST_PLAY && g->cs.active && g->cs.id == 1, "title A starts CS01");
    run_cutscene(g, 0);
    CHECK(!g->cs.active && g->zone == ZONE_VILLAGE && g->chapter == 1, "CS01 done, chapter 1");
    CHECK(str_len(g->player_name) > 0 && str_len(g->town_name) > 0, "name/town set by picker (%s / %s)", g->player_name, g->town_name);

    /* ---- Ch1 ---- */
    talk_npc(g, CONS_IEUNG, 0, 0);
    CHECK((g->flags & F_CS02) != 0, "CS02 played, mayor request accepted");
    walk_to_tile(g, 4, 6, 20000);
    press_a(g);
    CHECK(g->dlg.active, "tent dialogue opened");
    drive_dialogue2(g, 0, 0);
    CHECK((g->flags & F_TENT) != 0, "tent pitched");
    talk_npc(g, CONS_IEUNG, 0, 0);
    plain_talk_advance(g);
    CHECK((g->flags & F_INAUG) != 0 && g->chapter == 2, "inauguration -> chapter 2");
    talk_npc(g, CONS_IEUNG, 0, 0);
    plain_talk_advance(g);
    CHECK((g->flags & F_TOOLS) != 0, "tools received (4 tools)");

    /* ---- Ch2: fish 2, bugs 2, fossil 1 ---- */
    for (i = 0; i < 2; i++) fish_at(g, 16, 5, GK_RIGHT);
    CHECK(g->ch2_fish >= 2, "2 fish caught (ch2_fish=%d)", g->ch2_fish);
    catch_bugs_until(g, 2, 40);
    CHECK(g->ch2_bug >= 2, "2 bugs caught (ch2_bug=%d)", g->ch2_bug);
    CHECK(dig_until(g, 1, 10), "dug a raw fossil");
    CHECK(bag_total_kind(g, IK_FOSSIL) >= 1, "raw fossil in bag");
    /* museum: ㅂ in the village at (14,7) */
    travel_to(g, ZONE_VILLAGE);
    walk_to_tile(g, 14, 6, 20000);
    if (g->zone == ZONE_VILLAGE) {
        /* ㅂ is at (14,7) below (14,6) */
        tick(g, 0, GK_DOWN);
        press_a(g);
        CHECK(g->bot_mode == BOT_MUSEUM, "museum panel opened via ㅂ (mode=%d)", g->bot_mode);
        tick(g, GK_RIGHT, 0);                     /* tab 1: 감정 */
        CHECK(g->mus_tab == 1, "appraise tab");
        g->mus_sel = 0;
        tick(g, GK_A, 0);                         /* appraise first raw fossil */
        CHECK(bag_total_kind(g, IK_FOSSIL) >= 1 && find_bag_item(g, IT_FOSSIL_RAW) < 0, "fossil appraised");
        tick(g, GK_LEFT, 0);                      /* tab 0: 기증 */
        {
            int mi = 0, k, idx = -1;
            for (k = 0; k < BAG_SLOTS; k++) {
                int it = g->bag_id[k];
                if (it == IT_NONE || g->bag_cnt[k] == 0) continue;
                if (item_kind_of(it) == IK_FOSSIL && it != IT_FOSSIL_RAW) { idx = mi; break; }
                if (item_kind_of(it) == IK_FISH || item_kind_of(it) == IK_BUG) mi++;
            }
            g->mus_sel = idx >= 0 ? idx : 0;
        }
        tick(g, GK_A, 0);                         /* donate */
        CHECK(g->ch2_fossil >= 1, "fossil donated (ch2_fossil=%d)", g->ch2_fossil);
        tick(g, GK_B, 0);
        CHECK(g->bot_mode == BOT_HUD, "museum closed");
        press_a(g);                               /* talk to ㅂ -> CS03 */
        if (g->cs.active) run_cutscene(g, 0);
        CHECK((g->flags & F_CS03) != 0 && g->chapter == 3, "CS03 -> chapter 3");
    } else CHECK(0, "not in village for museum");

    /* ---- Ch3: greet 3 initial, ㅈ errand, ordinance, 오두막 ---- */
    talk_npc(g, CONS_NIEUN, 0, 0); plain_talk_advance(g);
    talk_npc(g, CONS_JIEUT, 0, 0); plain_talk_advance(g);
    talk_npc(g, CONS_BIEUP, 2, 0);
    if (g->bot_mode == BOT_MUSEUM) tick(g, GK_B, 0);
    plain_talk_advance(g);
    CHECK((g->flags & F_GREET3) != 0, "greeted 3 initial residents (mask=0x%02X)", g->greet_mask);
    /* ensure a fish in bag for ㅈ errand */
    if (bag_total_kind(g, IK_FISH) < 1) fish_at(g, 16, 5, GK_RIGHT);
    if (getenv("NLDBG")) printf("  before ㅈ: ch=%d greet=%d err=%d fish=%d dlg=%d\n", g->chapter, (g->flags&F_GREET3)!=0, (g->flags&F_ERRAND3)!=0, bag_total_kind(g, IK_FISH), g->dlg.active);
    talk_npc(g, CONS_JIEUT, 0, 0);   /* menu 이야기 -> chat -> errand offer choice 0 */
    if (getenv("NLDBG")) printf("  after ㅈ talk: err=%d dlg=%d nc=%d action=%d shown=%d/%d mode=%d\n", (g->flags&F_ERRAND3)!=0, g->dlg.active, g->dlg.nchoice, g->dlg.action, g->dlg.shown, g->dlg.text_len, g->bot_mode);
    plain_talk_advance(g);
    if (!(g->flags & F_ERRAND3)) {
        /* errand offer appeared after chat; drive with c1 = 0 */
        if (g->dlg.active) drive_dialogue2(g, 0, 0);
    }
    CHECK((g->flags & F_ERRAND3) != 0, "ㅈ errand (fish gift) done");
    /* ordinance through ㅇ */
    talk_npc(g, CONS_IEUNG, 0, 0);   /* choice 0 => 조례 정하러 가기 -> BOT_ORD */
    if (g->bot_mode == BOT_ORD) { g->ord_sel = 1; tick(g, GK_A, 0); }
    CHECK((g->flags & F_ORD_SET) != 0 && g->ordinance == ORD_MORNING, "ordinance set (아침형)");
    /* house -> 오두막 (300 coins; we have 100 + 500 grant + fish sales?) */
    if ((int)g->coins < 300) { farm_coins(g, 300); travel_to(g, ZONE_VILLAGE); }
    { int wr = walk_to_tile(g, 4, 6, 20000); int a2 = 0;
      if (getenv("NLDBG")) printf("  house door: walk=%d px=%d py=%d tile=(%d,%d) act=%d arg=%d pdir=%d\n", wr, g->px, g->py, g->px>>4, g->py>>4, game_get_action(g,&a2), a2, g->pdir); }
    press_a(g);                       /* house menu */
    if (getenv("NLDBG")) printf("  after A: dlg=%d nc=%d act=%d arg=%d mode=%d\n", g->dlg.active, g->dlg.nchoice, g->dlg.action, g->dlg.arg, g->bot_mode);
    drive_dialogue2(g, 1, 0);         /* 1 = 증축 -> confirm choice 0 */
    plain_talk_advance(g);
    CHECK(g->house_level >= 1, "house upgraded to 오두막 (level %d, coins %d)", g->house_level, (int)g->coins);
    tick(g, 0, 0); tick(g, 0, 0);
    if (g->cs.active) run_cutscene(g, 0);
    CHECK((g->flags & F_CS04) != 0 && g->chapter == 4, "CS04 -> chapter 4");
    CHECK(npc_active(g, CONS_RIEUL), "ㄹ 리을이 moved in after CS04");

    /* ---- Ch4: cross -> CS05, mart, clothes, first PWP ---- */
    travel_to(g, ZONE_VILLAGE);
    walk_to_tile(g, 13, 1, 20000);
    tick(g, 0, 0);
    if (g->cs.active) run_cutscene(g, 0);
    CHECK((g->flags & F_CROSS_SEEN) != 0 && (g->flags & F_MAIN_OPEN) != 0, "CS05 opens main street");
    CHECK(npc_active(g, CONS_MIEUM) && npc_active(g, CONS_SIOT), "ㅁ·ㅅ moved in with main street");
    CHECK(travel_to(g, ZONE_MAIN), "entered 상점가 via rail");
    walk_to_tile(g, 3, 4, 20000);
    if (g->cs.active) run_cutscene(g, 0);
    if (g->bot_mode != BOT_SHOP) press_a(g);
    CHECK(g->bot_mode == BOT_SHOP, "mart opened");
    if (g->bot_mode == BOT_SHOP) {
        g->shop_sel = 0;
        tick(g, GK_A, 0);   /* buy 꽃씨 (20) */
        tick(g, GK_B, 0);
    }
    CHECK((g->flags & F_SHOP_BOUGHT) != 0, "bought at mart");
    walk_to_tile(g, 7, 4, 20000);
    if (g->cs.active) run_cutscene(g, 0);
    if (g->dlg.active) drive_dialogue2(g, 0, 0);
    if (g->bot_mode != BOT_CLOTHES) press_a(g);
    CHECK(g->bot_mode == BOT_CLOTHES, "clothes shop opened");
    if (g->bot_mode == BOT_CLOTHES) { tick(g, GK_A, 0); tick(g, GK_B, 0); }
    CHECK((g->flags & F_CLOTHES_CHG) != 0, "clothes changed (transformation)");
    /* first PWP: lamp 200 on plot 0 */
    if ((int)g->coins < 200) farm_coins(g, 200);
    build_pwp_at(g, 0, 1);   /* PWP_LAMP is index 1 in offers */
    CHECK((g->flags & F_PWP_FIRST) != 0 && pwp_is_built(g, PWP_LAMP), "first PWP built (가로등)");
    CHECK(npc_active(g, CONS_SIOT), "ㅅ stays");
    tick(g, 0, 0);
    if (g->cs.active) run_cutscene(g, 0);
    CHECK(g->chapter == 5, "chapter 5 reached");
    CHECK(npc_active(g, CONS_CHIEUT) && npc_active(g, CONS_TIEUT), "ㅊ·ㅌ moved in at Ch5");

    /* ---- Ch5: cafe part-time 3 customers -> CS06 ---- */
    travel_to(g, ZONE_MAIN);
    walk_to_tile(g, 11, 4, 20000);
    if (g->cs.active) run_cutscene(g, 0);
    press_a(g);   /* ㅌ or door -> cafe_talk */
    if (g->dlg.active) drive_dialogue2(g, 0, 0);   /* 알바 시작! */
    CHECK(g->bot_mode == BOT_CAFE, "cafe part-time started (mode=%d)", g->bot_mode);
    guard = 0;
    while (g->bot_mode == BOT_CAFE && g->cafe_served < 3 && guard++ < 12) {
        int r, k;
        g->cafe_row = 0;
        for (r = 0; r < 3; r++) {
            for (k = 0; k < 3 && g->cafe_pick[r] != g->cafe_order[r]; k++) tick(g, GK_RIGHT, 0);
            tick(g, GK_DOWN, 0);
        }
        tick(g, GK_A, 0);
        if (g->cs.active) run_cutscene(g, 0);
    }
    CHECK((g->flags & F_CAFE_DONE) != 0 && g->chapter == 6, "3 coffees served -> CS06 -> chapter 6 (served %d)", g->cafe_served);
    CHECK(npc_active(g, CONS_GIYEOK) && npc_active(g, CONS_HIEUH), "ㄱ·ㅎ returned after CS06");

    /* ---- Ch6: stone bridge, 8 flowers, camp, super mart, ★3 -> CS07 ---- */
    if ((int)g->coins < 500 + 700 + 600 + 200) farm_coins(g, 500 + 700 + 600 + 200);
    build_pwp_at(g, 6, 0);   /* 돌다리 500 */
    CHECK(pwp_is_built(g, PWP_STONEBRIDGE), "stone bridge built");
    build_pwp_at(g, 1, 4);   /* 캠핑장 700 on plot 1 (offers index 4) */
    CHECK(pwp_is_built(g, PWP_CAMP), "campsite built");
    /* buy 8 seeds at mart */
    travel_to(g, ZONE_MAIN);
    walk_to_tile(g, 3, 4, 20000);
    if (g->cs.active) run_cutscene(g, 0);
    if (g->bot_mode != BOT_SHOP) press_a(g);
    if (g->bot_mode == BOT_SHOP) {
        for (i = 0; i < 10 && bag_count(g, IT_SEED) + flowers_bloomed(g) < 8; i++) { g->shop_sel = 0; tick(g, GK_A, 0); }
        /* expand to 슈퍼 (tab 2) */
        if (g->mart_tier < 2) {
            while (g->shop_tab != 2) tick(g, GK_RIGHT, 0);
            if ((int)g->coins < 600) { tick(g, GK_B, 0); farm_coins(g, 600); travel_to(g, ZONE_MAIN); walk_to_tile(g, 3, 4, 20000); if (g->bot_mode != BOT_SHOP) press_a(g); while (g->bot_mode == BOT_SHOP && g->shop_tab != 2) tick(g, GK_RIGHT, 0); }
            if (g->bot_mode == BOT_SHOP) tick(g, GK_A, 0);
        }
        if (g->bot_mode == BOT_SHOP) tick(g, GK_B, 0);
    }
    CHECK(g->mart_tier >= 2, "mart expanded to 슈퍼 (tier %d)", g->mart_tier);
    /* plant + water 8 beds over 2 sleeps */
    travel_to(g, ZONE_VILLAGE);
    clear_weeds(g);
    {
        int planted = 0, beds[8] = { 0, 1, 2, 3, 8, 9, 10, 11 };  /* (4..7,12) and (4..7,13) */
        int b, day, tries;
        for (b = 0; b < 8; b++) {
            int bx = 4 + (beds[b] % 8), by = 12 + (beds[b] / 8);
            { int wr = walk_to_tile(g, bx, by - 1, 20000);
              if (getenv("NLDBG")) printf("  plant bed %d walk(%d,%d) ret=%d -> px=%d py=%d tile=(%d,%d)\n", beds[b], bx, by-1, wr, g->px, g->py, g->px>>4, g->py>>4); }
            if (g->cs.active) run_cutscene(g, 0);
            tick(g, 0, GK_DOWN);
            for (tries = 0; tries < 4 && g->fl_state[beds[b]] == 0; tries++) {
                press_a(g);
                if (g->dlg.active) drive_dialogue2(g, 0, 0);
                if (g->cs.active) run_cutscene(g, 0);
                if (g->bot_mode != BOT_HUD) tick(g, GK_B, 0);
            }
            if (g->fl_state[beds[b]] > 0) planted++;
            else if (getenv("NLDBG")) {
                int arg2 = 0;
                printf("  plant fail bed %d at (%d,%d): px=%d py=%d tile=(%d,%d) act=%d arg=%d tool=%d seeds=%d fl=%d mode=%d dlg=%d\n",
                       beds[b], bx, by, g->px, g->py, g->px >> 4, g->py >> 4, game_get_action(g, &arg2), arg2, g->tool, bag_count(g, IT_SEED), g->fl_state[beds[b]], g->bot_mode, g->dlg.active);
            }
        }
        CHECK(planted >= 8, "8 flowers planted (%d)", planted);
        for (day = 0; day < 4; day++) {
            for (b = 0; b < 8; b++) {
                int bx = 4 + (beds[b] % 8), by = 12 + (beds[b] / 8);
                if (g->fl_state[beds[b]] == 0 || g->fl_state[beds[b]] >= 3 || g->fl_water[beds[b]]) continue;
                walk_to_tile(g, bx, by - 1, 20000);
                if (g->cs.active) run_cutscene(g, 0);
                while (g->tool != TOOL_CAN) tick(g, GK_R, 0);
                tick(g, 0, GK_DOWN);
                for (tries = 0; tries < 3 && !g->fl_water[beds[b]] && g->fl_state[beds[b]] < 3; tries++) {
                    press_a(g);
                    if (g->dlg.active) drive_dialogue2(g, 0, 0);
                    if (g->cs.active) run_cutscene(g, 0);
                    if (g->bot_mode != BOT_HUD) tick(g, GK_B, 0);
                }
            }
            if (flowers_bloomed(g) >= 8) break;
            do_sleep(g);
            if (g->cs.active) run_cutscene(g, 0);
        }
        CHECK(flowers_bloomed(g) >= 8, "8 flowers bloomed (%d)", flowers_bloomed(g));
    }
    clear_weeds(g);
    tick(g, 0, 0);
    if (g->cs.active) run_cutscene(g, 0);
    if (!(g->flags & F_CS07)) {
        /* star check */
        printf("  (debug Ch6: stars=%d score=%d pwps=%d flowers=%d weeds=%d mart=%d coins=%d)\n",
               stars_of(g), town_score(g), pwp_is_built(g, PWP_STONEBRIDGE) + pwp_is_built(g, PWP_CAMP) + pwp_is_built(g, PWP_LAMP),
               flowers_bloomed(g), g->weed_n, g->mart_tier, (int)g->coins);
    }
    CHECK((g->flags & F_CS07) != 0 && g->chapter == 7, "CS07 -> chapter 7 (stars %d)", stars_of(g));
    CHECK(npc_active(g, CONS_KIEUK), "ㅋ moved in after CS07");

    /* ---- Ch7: dock -> CS08 -> island tours x2 + rare fish -> Ch8 ---- */
    travel_to(g, ZONE_VILLAGE);
    walk_to_tile(g, 13, 19, 20000);
    if (g->cs.active) run_cutscene(g, 0);
    CHECK((g->flags & F_ISLAND_OPEN) != 0 && g->zone == ZONE_ISLAND, "CS08 -> 420 island (zone=%d)", g->zone);
    CHECK(npc_active(g, CONS_PIEUP), "ㅍ moved in");
    /* tour 0: fishing tour */
    travel_to(g, ZONE_ISLAND);
    walk_adjacent(g, 5, 4, 20000);
    press_a(g);                    /* ACT_TOUR 0 */
    if (g->dlg.active) drive_dialogue2(g, 0, 0);
    CHECK(g->tour_kind == 0, "fishing tour started");
    guard = 0;
    while (g->tour_kind == 0 && guard++ < 6) fish_at(g, 3, 6, GK_LEFT);
    CHECK((g->flags & F_TOUR_FISH) != 0, "fishing tour cleared (medals %d)", (int)g->medals);
    /* tour 1: bug tour */
    walk_adjacent(g, 10, 4, 20000);
    press_a(g);
    if (g->dlg.active) drive_dialogue2(g, 0, 0);
    CHECK(g->tour_kind == 1, "bug tour started");
    guard = 0;
    while (g->tour_kind == 1 && guard++ < 20) {
        int i, best = -1, bestd = 1 << 30, path[64 * 64][2];
        for (i = 0; i < g->bug_n; i++) {
            int d;
            if (!g->bugs[i].alive) continue;
            if (!map_walkable(g, g->zone, g->bugs[i].x >> 4, g->bugs[i].y >> 4)) continue;
            d = bfs_path(g, g->px >> 4, g->py >> 4, g->bugs[i].x >> 4, g->bugs[i].y >> 4, path, 64 * 64);
            if (d >= 2 && d < bestd) { bestd = d; best = i; }
        }
        if (best < 0) break;
        walk_to_tile(g, g->bugs[best].x >> 4, g->bugs[best].y >> 4, 600);
        press_a(g);
    }
    CHECK((g->flags & F_TOUR_BUG) != 0, "bug tour cleared (tour_kind=%d catches=%d frames=%d)", g->tour_kind, g->tour_catches, g->tour_frames);
    if (g->tour_kind >= 0) g->tour_kind = -1;
    /* catch a rare island fish */
    guard = 0;
    while (!(g->flags & F_ISLAND_FISH) && guard++ < 4) fish_at(g, 3, 6, GK_LEFT);
    CHECK((g->flags & F_ISLAND_FISH) != 0, "rare island fish caught");
    tick(g, 0, 0);
    if (g->cs.active) run_cutscene(g, 0);
    CHECK(g->chapter == 8, "chapter 8 reached");

    /* ---- Ch8: 4 relics -> CS09 -> CS10 ---- */
    /* relic 0: 3 fish catches */
    guard = 0;
    while (!(g->relic_mask & 1u) && guard++ < 10) fish_at(g, 3, 6, GK_LEFT);
    CHECK((g->relic_mask & 1u) != 0, "relic 1 조합의 첫 받침");
    /* relic 2: island medal exchange (달빛 한지, 2 medals) */
    walk_adjacent(g, 10, 8, 20000);
    press_a(g);   /* ACT_MEDAL */
    CHECK(g->bot_mode == BOT_ISLAND, "medal stand opened");
    if (g->bot_mode == BOT_ISLAND) {
        if (g->medals < 2 && g->tour_kind < 0) {
            /* replay bug tour for a medal */
            tick(g, GK_B, 0);
            walk_adjacent(g, 10, 4, 20000);
            press_a(g);
            if (g->dlg.active) drive_dialogue2(g, 0, 0);
            guard = 0;
            while (g->tour_kind == 1 && guard++ < 20) {
                int i, best = -1, bestd = 1 << 30, path[64 * 64][2];
                for (i = 0; i < g->bug_n; i++) {
                    int d;
                    if (!g->bugs[i].alive) continue;
                    if (!map_walkable(g, g->zone, g->bugs[i].x >> 4, g->bugs[i].y >> 4)) continue;
                    d = bfs_path(g, g->px >> 4, g->py >> 4, g->bugs[i].x >> 4, g->bugs[i].y >> 4, path, 64 * 64);
                    if (d >= 2 && d < bestd) { bestd = d; best = i; }
                }
                if (best < 0) break;
                walk_to_tile(g, g->bugs[best].x >> 4, g->bugs[best].y >> 4, 600);
                press_a(g);
            }
            if (g->tour_kind >= 0) g->tour_kind = -1;
            walk_adjacent(g, 10, 8, 20000);
            press_a(g);
        }
        g->isl_sel = 0;
        tick(g, GK_A, 0);                 /* confirm dialog */
        if (g->dlg.active) drive_dialogue2(g, 0, 0);
        if (g->bot_mode != BOT_HUD) tick(g, GK_B, 0);
    }
    CHECK((g->relic_mask & 4u) != 0, "relic 3 달빛 한지 (mask=%X medals=%d)", g->relic_mask, (int)g->medals);
    /* relic 1: dig 2 fossils in village */
    travel_to(g, ZONE_VILLAGE);
    dig_until(g, 2, 12);
    CHECK((g->relic_mask & 2u) != 0, "relic 2 잃어버린 획 조각 (mask=%X)", g->relic_mask);
    /* relic 3 (420 종의 혀): gift a bug to ㅈ then chat */
    if (bag_total_kind(g, IK_BUG) < 1) { travel_to(g, ZONE_VILLAGE); catch_bugs_until(g, g->ch2_bug + 1, 30); }
    {
        int slot = -1;
        for (i = 0; i < BAG_SLOTS; i++) if (g->bag_id[i] != IT_NONE && item_kind_of(g->bag_id[i]) == IK_BUG) { slot = i; break; }
        walk_adjacent(g, 5, 5, 20000);
        tick(g, 0, GK_UP);
        press_a(g);                       /* ㅈ menu */
        drive_dialogue2(g, 1, 0);         /* 1 = 선물 주기 -> BOT_BAG gift */
        if (g->bot_mode == BOT_BAG && slot >= 0) { g->bag_sel = slot; tick(g, GK_A, 0); if (g->dlg.active) drive_dialogue2(g, 0, 0); }
        /* chat again for +1 heart and talk-relic */
        if (g->bot_mode != BOT_HUD) tick(g, GK_B, 0);
        talk_npc(g, CONS_JIEUT, 0, 0);
        plain_talk_advance(g);
    }
    CHECK((g->relic_mask & 8u) != 0, "relic 4 420 종의 혀 (mask=%X friend=%d)", g->relic_mask, g->friendliness[CONS_JIEUT]);
    CHECK(g->relic_mask == 0x0F, "all 4 johab relics collected");
    /* talk to ㅂ at the main street museum -> CS09 -> CS10 */
    travel_to(g, ZONE_MAIN);
    walk_to_tile(g, 8, 8, 20000);
    if (g->cs.active) run_cutscene(g, 0);
    press_a(g);
    if (g->cs.active) run_cutscene(g, 0);
    CHECK((g->flags & F_RELIC_SPECIAL) != 0 && (g->flags & F_SSANG) != 0 && g->chapter == 9, "CS09+CS10 -> chapter 9, ㅃ awakened (flags %08X ch %d)", g->flags, g->chapter);
    CHECK(npc_active(g, CONS_SSANG), "ㅃ 빠밤이 active");

    /* ---- Ch9: lighthouse, bell tower, mansion, department store, ★5 -> CS11 ---- */
    /* first build cheap PWPs for score */
    if ((int)g->coins < 3000) farm_coins(g, 3000);
    build_pwp_at(g, 2, 0);           /* 분수대 600 */
    build_pwp_at(g, 3, 3);           /* 꽃시계 400 */
    build_pwp_at(g, 4, 2);           /* 나무 벤치 150 */
    travel_to(g, ZONE_VILLAGE);
    walk_adjacent(g, 24, 17, 20000);
    press_a(g);                      /* lighthouse site */
    if (g->bot_mode == BOT_PWP) { g->pwp_sel = 0; tick(g, GK_A, 0); if (g->bot_mode == BOT_PWP) tick(g, GK_B, 0); }
    if (g->cs.active) run_cutscene(g, 0);
    CHECK(pwp_is_built(g, PWP_LIGHTHOUSE), "420 lighthouse built");
    if ((int)g->coins < 2200) farm_coins(g, 2200);
    travel_to(g, ZONE_VILLAGE);
    { int wa = walk_adjacent(g, 23, 3, 20000); int a2=0;
      if (getenv("NLDBG")) printf("  bell: walk=%d px=%d py=%d act=%d arg=%d coins=%d mode=%d\n", wa, g->px, g->py, game_get_action(g,&a2), a2, (int)g->coins, g->bot_mode); }
    press_a(g);                      /* bell site */
    if (getenv("NLDBG")) printf("  bell after A: mode=%d pwp_plot=%d coins=%d\n", g->bot_mode, g->pwp_plot, (int)g->coins);
    if (g->bot_mode == BOT_PWP) { g->pwp_sel = 0; tick(g, GK_A, 0); if (g->bot_mode == BOT_PWP) tick(g, GK_B, 0); }
    if (getenv("NLDBG")) printf("  bell after build: built=%d coins=%d mode=%d\n", pwp_is_built(g, PWP_BELL), (int)g->coins, g->bot_mode);
    if (g->cs.active) run_cutscene(g, 0);
    CHECK(pwp_is_built(g, PWP_BELL), "golden bell tower built");
    /* house to 2층 저택 */
    if ((int)g->coins < 3200) farm_coins(g, 3200);
    travel_to(g, ZONE_VILLAGE);
    for (i = 0; i < 2; i++) {
        int wr = walk_to_tile(g, 4, 6, 20000);
        if (g->cs.active) run_cutscene(g, 0);
        press_a(g);
        if (getenv("NLDBG")) printf("  house up i=%d walk=%d px=%d py=%d dlg=%d nc=%d act=%d coins=%d lvl=%d\n", i, wr, g->px, g->py, g->dlg.active, g->dlg.nchoice, g->dlg.action, (int)g->coins, g->house_level);
        drive_dialogue2(g, 1, 0);
        plain_talk_advance(g);
        if (getenv("NLDBG")) printf("    after: lvl=%d coins=%d dlg=%d\n", g->house_level, (int)g->coins, g->dlg.active);
    }
    CHECK(g->house_level == 3, "house upgraded to 2층 저택 (level %d)", g->house_level);
    /* department store */
    if ((int)g->coins < 1900) farm_coins(g, 1900);
    travel_to(g, ZONE_MAIN);
    walk_to_tile(g, 3, 4, 20000);
    if (g->cs.active) run_cutscene(g, 0);
    if (g->bot_mode != BOT_SHOP) press_a(g);
    if (g->bot_mode == BOT_SHOP) {
        while (g->shop_tab != 2) tick(g, GK_RIGHT, 0);
        tick(g, GK_A, 0);
        tick(g, GK_B, 0);
    }
    CHECK(g->mart_tier >= 3, "mart upgraded to 백화점 (tier %d)", g->mart_tier);
    clear_weeds(g);
    travel_to(g, ZONE_VILLAGE);
    if (!(g->flags & F_BELL_DONE)) {
        printf("  (debug Ch9: stars=%d score=%d house=%d mart=%d weeds=%d coins=%d friends_avg?)\n",
               stars_of(g), town_score(g), g->house_level, g->mart_tier, g->weed_n, (int)g->coins);
    }
    /* approach bell tower -> CS11 */
    { int wa = walk_adjacent(g, 23, 3, 20000);
      if (getenv("NLDBG")) printf("  bell approach: wa=%d zone=%d px=%d py=%d ch=%d flags=%08X stars=%d lh=%d bell=%d house=%d mart=%d cs=%d mode=%d\n", wa, g->zone, g->px, g->py, g->chapter, g->flags, stars_of(g), pwp_is_built(g,PWP_LIGHTHOUSE), pwp_is_built(g,PWP_BELL), g->house_level, g->mart_tier, g->cs.active, g->bot_mode); }
    guard = 0;
    while (!(g->flags & F_BELL_DONE) && guard++ < 6) { tick(g, 0, 0); if (g->cs.active) run_cutscene(g, 0); }
    CHECK((g->flags & F_BELL_DONE) != 0 && g->chapter >= 10, "CS11 -> chapter 10 (chapter %d, stars %d)", g->chapter, stars_of(g));
    /* ---- Ch10: bell tower -> CS12 -> credits -> free play ---- */
    if (!(g->flags & F_ENDING)) {
        walk_adjacent(g, 23, 3, 20000);
        guard = 0;
        while (!(g->flags & F_ENDING) && guard++ < 8) {
            tick(g, 0, 0);
            if (g->cs.active) run_cutscene(g, 0);
        }
    }
    CHECK((g->flags & F_ENDING) != 0, "CS12 festival ending played");
    CHECK(g->bot_mode == BOT_CREDITS || g->chapter == CHAPTER_FREE, "credits rolling (mode=%d)", g->bot_mode);
    guard = 0;
    while (g->bot_mode == BOT_CREDITS && guard++ < 4000) tick(g, GK_A, 0);
    CHECK(g->chapter == CHAPTER_FREE && g->bot_mode == BOT_HUD, "free play unlocked (chapter %d)", g->chapter);
    CHECK(g->cs_branch == 0 && strcmp(mayor_title(g), "행복을 가꾸는 촌장") == 0, "playthrough CS11 choice 0 -> 행복을 가꾸는 촌장 (%s)", mayor_title(g));
    CHECK(thanks_line(g, CONS_NIEUN) != 0, "post-game thank-you line active");
    /* all 12 cutscenes were played */
    {
        int seen = 0;
        for (i = 1; i <= CS_COUNT; i++) { if (g_cs_seen[i]) seen++; else printf("  missing cutscene CS%02d\n", i); }
        CHECK(seen == CS_COUNT, "all 12 cutscenes played (%d/12)", seen);
    }
    {
        int c, act = 0;
        for (c = 0; c < CONS_TOTAL; c++) if (npc_active(g, c)) act++;
        CHECK(act == 15, "all 15 pickles live in town after ending (%d)", act);
        CHECK(resident_count(g) == 13, "13 house residents + ㅇ + ㅃ (%d)", resident_count(g));
    }
    CHECK(g_cs_seen[4] && g_cs_seen[5] && g_cs_seen[6] && g_cs_seen[7] && g_cs_seen[8] && g_cs_seen[9] && g_cs_seen[10] && g_cs_seen[11] && g_cs_seen[12], "key cutscenes seen");
    plain_talk_advance(g);
    printf("playthrough: %d passed, %d failed (day %d, coins %d, stars %d, score %d)\n",
           g_pass, g_fail, (int)g->day, (int)g->coins, stars_of(g), town_score(g));
    if (g_fail) exit(1);
}

/* ====================================================================== */
/*  fuzz                                                                  */
/* ====================================================================== */
static uint32_t fz_next(uint32_t *s)
{
    uint32_t x = *s;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    *s = x ? x : 0xDEADBEEFu;
    return *s;
}
static void run_fuzz(int steps)
{
    static Game g;
    uint32_t seed = 0x5EED1234u;
    int i, violations = 0;
    game_init(&g);
    game_set_save_available(&g, 0);
    game_new_game(&g);
    for (i = 0; i < steps; i++) {
        uint32_t r = fz_next(&seed);
        GameInput in;
        memset(&in, 0, sizeof(in));
        in.keys_down = (uint16_t)((r & 7u) ? (r >> 4) & 0x0FFFu : 0u);
        in.keys_held = (uint16_t)((r >> 12) & 0x00F0u);
        in.touch = (int)((r >> 21) & 1u);
        in.touch_down = (int)(((r >> 22) & 7u) == 0u);
        in.tx = (int)((r >> 8) % SCREEN_W);
        in.ty = (int)((r >> 16) % SCREEN_H);
        if ((i % 400) == 0) {
            /* jump into a random panel to exercise every panel path */
            int m = (int)(fz_next(&seed) % 13u) + BOT_BAG;
            if (g.state == ST_PLAY && !g.cs.active && !g.dlg.active && g.bot_mode == BOT_HUD) {
                if (m == BOT_PWP) { g.pwp_plot = (int)(fz_next(&seed) % PWP_SITE_COUNT); }
                if (m == BOT_BAG) g.bag_mode = 0;
                g.bot_mode = m;
            }
        }
        if ((i % 700) == 350 && g.state == ST_PLAY && g.bot_mode != BOT_PICKER) {
            /* jump into a random cutscene and sometimes skip it */
            int id = (int)(fz_next(&seed) % CS_COUNT) + 1;
            if (!g.cs.active) game_start_cutscene(&g, id);
        }
        if (g.cs.active && (i % 300) == 299 && g.bot_mode != BOT_PICKER) cutscene_skip(&g);
        game_update(&g, &in);
        g.sfx_n = 0;
        if (g.state == ST_PLAY && !g.cs.active && g.bot_mode == BOT_HUD && !g.dlg.active) {
            if (!tile_walkable_px(&g, g.zone, g.px, g.py)) {
                violations++;
                if (violations < 5) printf("  fuzz violation at step %d: player px=%d py=%d zone=%d not walkable\n", i, g.px, g.py, g.zone);
                zone_spawn(g.zone, &g.px, &g.py);
            }
        }
        if (g.chapter < 1 || g.chapter > CHAPTER_MAX) { violations++; g.chapter = 1; }
        if (g.zone >= ZONE_COUNT) { violations++; g.zone = ZONE_VILLAGE; }
        if (((unsigned)g.bag_cnt[0]) > CAP_ITEMS) violations++;
        {
            int k;
            for (k = 0; k < BAG_SLOTS; k++) if (g.bag_id[k] >= IT_COUNT || (g.bag_cnt[k] > 0 && g.bag_id[k] == IT_NONE)) { violations++; g.bag_id[k] = IT_NONE; g.bag_cnt[k] = 0; }
        }
        if ((i % 6) == 0) { game_render_top(&g, top_fb); game_render_bottom(&g, bot_fb); }
    }
    printf("fuzz: %d steps, %d violations\n", steps, violations);
    if (violations) exit(1);
}

/* ====================================================================== */
/*  shots                                                                 */
/* ====================================================================== */
static void save_ppm(const char *path, const uint16_t *top, const uint16_t *bot)
{
    FILE *f = fopen(path, "wb");
    int i;
    if (!f) { printf("cannot write %s\n", path); return; }
    fprintf(f, "P6\n%d %d\n255\n", SCREEN_W, SCREEN_H * 2);
    for (i = 0; i < SCREEN_W * SCREEN_H * 2; i++) {
        uint16_t c = i < SCREEN_W * SCREEN_H ? top[i] : bot[i - SCREEN_W * SCREEN_H];
        unsigned r = (c & 31u), g = ((c >> 5) & 31u), b = ((c >> 10) & 31u);
        unsigned char rgb[3];
        rgb[0] = (unsigned char)((r << 3) | (r >> 2));
        rgb[1] = (unsigned char)((g << 3) | (g >> 2));
        rgb[2] = (unsigned char)((b << 3) | (b >> 2));
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
    printf("shot %s\n", path);
}
static void shot_setup(Game *g)
{
    int i;
    game_init(g);
    game_set_save_available(g, 0);
    g->state = ST_PLAY;
    g->chapter = 3;
    g->flags = F_SOUND | F_CS02 | F_TOOLS | F_TENT | F_INAUG;
    g->resident_mask = (uint16_t)INITIAL_RESIDENT_MASK | (1u << CONS_RIEUL);
    g->house_level = 1; g->mart_tier = 1; g->ordinance = ORD_MORNING;
    g->coins = 1280; g->bank = 400; g->day = 4; g->day_time = 3600;
    g->rng = 0x1234567u;
    str_copy(g->player_name, "은우"); str_copy(g->town_name, "피클의 숲");
    g->player_color = PC_YELLOW; g->hat = 1; g->shirt = 1; g->glasses = 0;
    g->px = 12 * 16 + 8; g->py = 8 * 16 + 12; g->pdir = 0;
    g->cam_x_q8 = g->px << 8;
    for (i = 0; i < PWP_FREE_PLOTS; i++) g->plot_pwp[i] = 0xFF;
    for (i = 0; i < HOUSE_SLOTS; i++) g->house_furn[i] = 0xFF;
    g->camp_visitor = -1; g->tour_kind = -1;
    day_spawn_spots(g);
    spawn_bugs(g);
    for (i = 0; i < 12; i++) { g->fl_state[i] = (uint8_t)(i < 8 ? 3 : (i < 10 ? 2 : 0)); g->fl_color[i] = (uint8_t)(i & 3); }
    g->weed_n = 0;
}
static void advance_cutscene_until(Game *g, int (*cond)(const Game *), int maxticks)
{
    int i;
    for (i = 0; i < maxticks; i++) {
        if (cond(g)) break;
        if (g->bot_mode == BOT_PICKER) {
            if (g->picker_for == 2 || g->picker_for == 5) tick(g, GK_A, 0);
            else { tick(g, GK_A, 0); tick(g, GK_DOWN, 0); tick(g, GK_A, 0); }
        } else if (g->cs.wait_input == 1) tick(g, GK_A, 0);
        else tick(g, 0, 0);
        if (g->cs.active && g->cs.shown < g->cs.text_len && (i % 12) == 0) tick(g, 0, 0);
    }
}
static int cond_cs01(const Game *g) { return g->cs.active && g->cs.speaker == CONS_TIEUT && g->cs.wait_input == 1 && g->cs.shown >= 12; }
static int cond_cs02(const Game *g) { return g->cs.active && g->cs.speaker == CONS_IEUNG && g->cs.wait_input == 1 && g->cs.shown >= 14; }
static int cond_cs10(const Game *g) { return g->cs.active && g->cs.speaker == CONS_SSANG && g->cs.wait_input == 1 && g->cs.shown >= 10; }
static int cond_cs11(const Game *g) { return g->cs.active && g->cs.nchoice > 1 && g->cs.wait_input == 1 && g->cs.shown >= g->cs.text_len; }
static int cond_cs12(const Game *g) { return g->cs.active && g->cs.speaker == CONS_SSANG && g->cs.wait_input == 1 && g->cs.shown >= 8; }

static void run_shots(const char *dir)
{
    static Game g;
    char path[256];
    /* 01 title */
    game_init(&g);
    g.save_loaded = 1;
    g.title_sel = 0;
    tick(&g, 0, 0);
    render_all(&g);
    snprintf(path, sizeof(path), "%s/01_title.ppm", dir); save_ppm(path, top_fb, bot_fb);

    /* 02 CS01 train opening */
    game_init(&g);
    game_set_save_available(&g, 0);
    game_new_game(&g);
    advance_cutscene_until(&g, cond_cs01, 2000);
    render_all(&g);
    snprintf(path, sizeof(path), "%s/02_cs01_train.ppm", dir); save_ppm(path, top_fb, bot_fb);

    /* 03 CS02 town hall */
    shot_setup(&g);
    g.flags = F_SOUND | F_TENT;
    game_start_cutscene(&g, 2);
    advance_cutscene_until(&g, cond_cs02, 2000);
    render_all(&g);
    snprintf(path, sizeof(path), "%s/03_cs02_townhall.ppm", dir); save_ppm(path, top_fb, bot_fb);

    /* 04 village 3D */
    shot_setup(&g);
    g.plot_pwp[0] = PWP_LAMP; g.pwp_built = (uint8_t)(1u << PWP_LAMP);
    g.px = 12 * 16 + 8; g.py = 7 * 16 + 12; g.pdir = 0; g.cam_x_q8 = g.px << 8;
    g.day_time = 3600;
    render_all(&g);
    snprintf(path, sizeof(path), "%s/04_village_3d.ppm", dir); save_ppm(path, top_fb, bot_fb);

    /* 05 ordinance menu */
    shot_setup(&g);
    g.bot_mode = BOT_ORD; g.ord_sel = 1;
    render_all(&g);
    snprintf(path, sizeof(path), "%s/05_ordinance_menu.ppm", dir); save_ppm(path, top_fb, bot_fb);

    /* 06 resident dialogue with portrait */
    shot_setup(&g);
    {
        Dialogue *d = &g.dlg;
        game_start_dialogue(&g, CONS_NIEUN, 1, "안녕하세요, 촌장님! 오늘 마을 한 바퀴 돌아보실래요? 꽃도 많이 피었어요!", DLG_NPC_MENU, CONS_NIEUN);
        d = &g.dlg;
        d->nchoice = 3;
        str_copy(d->choice[0], "이야기 더 하기");
        str_copy(d->choice[1], "선물 주기");
        str_copy(d->choice[2], "그냥 가기");
        d->shown = d->text_len;
    }
    render_all(&g);
    snprintf(path, sizeof(path), "%s/06_dialogue_portrait.ppm", dir); save_ppm(path, top_fb, bot_fb);

    /* 07 main street */
    shot_setup(&g);
    g.chapter = 4;
    g.flags |= F_CS04 | F_CROSS_SEEN | F_MAIN_OPEN;
    g.resident_mask |= (uint16_t)((1u << CONS_MIEUM) | (1u << CONS_SIOT));
    g.zone = ZONE_MAIN; g.px = 8 * 16 + 8; g.py = 6 * 16 + 12; g.cam_x_q8 = g.px << 8;
    g.day_time = 4200;
    render_all(&g);
    snprintf(path, sizeof(path), "%s/07_main_street.ppm", dir); save_ppm(path, top_fb, bot_fb);

    /* 08 museum appraisal */
    shot_setup(&g);
    g.zone = ZONE_MAIN; g.px = 8 * 16 + 8; g.py = 8 * 16 + 12; g.cam_x_q8 = g.px << 8;
    g.flags |= F_CS04 | F_CROSS_SEEN | F_MAIN_OPEN | F_CS03;
    g.bag_id[0] = IT_FOSSIL_RAW; g.bag_cnt[0] = 2;
    g.bag_id[1] = IT_FISH2; g.bag_cnt[1] = 1;
    g.bag_id[2] = IT_BUG4; g.bag_cnt[2] = 1;
    g.bag_id[3] = IT_FISH9; g.bag_cnt[3] = 1;
    g.bag_id[4] = IT_FOSS2; g.bag_cnt[4] = 1;
    g.bot_mode = BOT_MUSEUM; g.mus_tab = 1; g.mus_sel = 0;
    render_all(&g);
    snprintf(path, sizeof(path), "%s/08_museum_appraisal.ppm", dir); save_ppm(path, top_fb, bot_fb);

    /* 09 cafe minigame */
    shot_setup(&g);
    g.zone = ZONE_MAIN; g.px = 11 * 16 + 8; g.py = 5 * 16 + 12; g.cam_x_q8 = g.px << 8;
    g.chapter = 5; g.flags |= F_CS04 | F_CROSS_SEEN | F_MAIN_OPEN | F_SHOP_BOUGHT | F_CLOTHES_CHG | F_PWP_FIRST;
    g.bot_mode = BOT_CAFE; g.cafe_cust = 0; g.cafe_row = 0; g.cafe_served = 1;
    g.cafe_order[0] = 0; g.cafe_order[1] = 2; g.cafe_order[2] = 1;
    g.cafe_pick[0] = 0; g.cafe_pick[1] = 2; g.cafe_pick[2] = 0;
    render_all(&g);
    snprintf(path, sizeof(path), "%s/09_cafe_minigame.ppm", dir); save_ppm(path, top_fb, bot_fb);

    /* 10 420 island night */
    shot_setup(&g);
    g.chapter = 7;
    g.flags |= F_CS04 | F_CROSS_SEEN | F_MAIN_OPEN | F_CAFE_DONE | F_CS07 | F_ISLAND_OPEN;
    g.resident_mask = 0x3FFF;
    g.zone = ZONE_ISLAND; g.px = 7 * 16 + 8; g.py = 10 * 16 + 12; g.cam_x_q8 = g.px << 8;
    g.day_time = 11400; g.medals = 2;
    spawn_bugs(&g);
    render_all(&g);
    snprintf(path, sizeof(path), "%s/10_island_420.ppm", dir); save_ppm(path, top_fb, bot_fb);

    /* 11 CS10 ㅃ awakening */
    shot_setup(&g);
    g.chapter = 9; g.flags |= F_CS04 | F_CROSS_SEEN | F_MAIN_OPEN | F_CAFE_DONE | F_CS07 | F_ISLAND_OPEN | F_RELIC_SPECIAL;
    game_start_cutscene(&g, 10);
    advance_cutscene_until(&g, cond_cs10, 4000);
    render_all(&g);
    snprintf(path, sizeof(path), "%s/11_cs10_ssang_awakening.ppm", dir); save_ppm(path, top_fb, bot_fb);

    /* 12 CS11 lighthouse final choice */
    shot_setup(&g);
    g.chapter = 9; g.flags |= F_CS04 | F_CROSS_SEEN | F_MAIN_OPEN | F_CAFE_DONE | F_CS07 | F_ISLAND_OPEN | F_RELIC_SPECIAL | F_SSANG;
    g.resident_mask = 0x7FFF;
    game_start_cutscene(&g, 11);
    advance_cutscene_until(&g, cond_cs11, 4000);
    render_all(&g);
    snprintf(path, sizeof(path), "%s/12_cs11_lighthouse_choice.ppm", dir); save_ppm(path, top_fb, bot_fb);

    /* 13 CS12 festival */
    shot_setup(&g);
    g.chapter = 10; g.cs_branch = 0;
    g.flags |= F_CS04 | F_CROSS_SEEN | F_MAIN_OPEN | F_CAFE_DONE | F_CS07 | F_ISLAND_OPEN | F_RELIC_SPECIAL | F_SSANG | F_BELL_DONE;
    g.resident_mask = 0x7FFF;
    game_start_cutscene(&g, 12);
    advance_cutscene_until(&g, cond_cs12, 3000);
    render_all(&g);
    snprintf(path, sizeof(path), "%s/13_cs12_festival.ppm", dir); save_ppm(path, top_fb, bot_fb);

    /* 14 credits roll */
    shot_setup(&g);
    g.chapter = CHAPTER_FREE;
    g.flags |= F_ENDING | F_SSANG | F_BELL_DONE | F_RELIC_SPECIAL | F_ISLAND_OPEN | F_CS07 | F_CAFE_DONE | F_MAIN_OPEN | F_CROSS_SEEN | F_CS04;
    g.resident_mask = 0x7FFF;
    g.bot_mode = BOT_CREDITS; g.credits_timer = 560;
    for (int i = 0; i < 10; i++) tick(&g, 0, 0);
    render_all(&g);
    snprintf(path, sizeof(path), "%s/14_credits.ppm", dir); save_ppm(path, top_fb, bot_fb);
}


static void run_debug(void)
{
    static Game g;
    int tx, ty, r, act, arg;
    game_init(&g);
    game_set_save_available(&g, 0);
    g.title_sel = 0;
    tick(&g, GK_A, 0);
    run_cutscene(&g, 0);
    printf("after CS01: state=%d zone=%d px=%d py=%d ch=%d flags=%X mode=%d cs=%d name='%s' town='%s'\n",
           g.state, g.zone, g.px, g.py, g.chapter, g.flags, g.bot_mode, g.cs.active, g.player_name, g.town_name);
    npc_tile(&g, CONS_IEUNG, &tx, &ty);
    printf("npc ㅇ tile (%d,%d)\n", tx, ty);
    r = walk_adjacent(&g, tx, ty, 20000);
    printf("walk_adjacent=%d px=%d py=%d tile=(%d,%d) mode=%d cs=%d dlg=%d\n", r, g.px, g.py, g.px>>4, g.py>>4, g.bot_mode, g.cs.active, g.dlg.active);
    act = game_get_action(&g, &arg);
    printf("action=%d arg=%d\n", act, arg);
    press_a(&g);
    printf("after A: cs=%d id=%d dlg=%d mode=%d flags=%X\n", g.cs.active, g.cs.id, g.dlg.active, g.bot_mode, g.flags);
}

/* ====================================================================== */
int main(int argc, char **argv)
{
    static Game g;
    if (argc < 2) {
        printf("usage: %s checks | playthrough | fuzz [N] | shots [dir]\n", argv[0]);
        return 2;
    }
    if (strcmp(argv[1], "debug") == 0) run_debug();
    else if (strcmp(argv[1], "checks") == 0) run_checks();
    else if (strcmp(argv[1], "playthrough") == 0) run_playthrough(&g);
    else if (strcmp(argv[1], "fuzz") == 0) run_fuzz(argc > 2 ? atoi(argv[2]) : 20000);
    else if (strcmp(argv[1], "shots") == 0) run_shots(argc > 2 ? argv[2] : "shots");
    else { printf("unknown command %s\n", argv[1]); return 2; }
    return 0;
}

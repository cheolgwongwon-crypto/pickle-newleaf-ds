/*
 * systems.c - PICKLE FOREST: NEW LEAF DS gameplay systems:
 * inventory, encyclopedia, museum, house, public works, town rating,
 * residents & move-ins, fishing/catching, island tours, cafe part-time,
 * letters & bank, relics and the daily cycle.
 */
#include <string.h>
#include "game.h"

static uint32_t rnd(Game *g)
{
    uint32_t x = g->rng ? g->rng : 0x4200C0DEu;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    g->rng = x ? x : 0x4200C0DEu;
    return g->rng;
}
static int popcount16(unsigned v)
{
    int n = 0;
    while (v) { n += (int)(v & 1u); v >>= 1; }
    return n;
}
static int popcount64(uint64_t v)
{
    int n = 0;
    while (v) { n += (int)(v & 1u); v >>= 1; }
    return n;
}

/* ====================================================================== */
/*  time, season, weather                                                  */
/* ====================================================================== */
int day_phase(int t)
{
    if (t < DAY_MORN_END) return TIME_MORNING;
    if (t < DAY_SUNSET_AT) return TIME_DAY;
    if (t < DAY_NIGHT_AT) return TIME_SUNSET;
    return TIME_NIGHT;
}
const char *time_name(int phase)
{
    switch (phase) {
        case TIME_MORNING: return "아침";
        case TIME_DAY: return "낮";
        case TIME_SUNSET: return "노을";
        default: return "밤";
    }
}
int season_of(const Game *g) { return (int)((g->day / 3u) % 4u); }
const char *season_name(int s)
{
    switch (s & 3) {
        case SEASON_SPRING: return "봄";
        case SEASON_SUMMER: return "여름";
        case SEASON_AUTUMN: return "가을";
        default: return "겨울";
    }
}
static uint32_t hash_day(uint32_t d)
{
    uint32_t h = d * 2654435761u + 0x9E3779B9u;
    h ^= h >> 15; h *= 0x85EBCA6Bu; h ^= h >> 13;
    return h;
}
int weather_of(const Game *g)
{
    int s = season_of(g);
    uint32_t h = hash_day((uint32_t)g->day / 3u + 7u);
    if (s == SEASON_SUMMER && (h % 3u) == 0u) return 1;   /* 여름 소나기 */
    if (s == SEASON_WINTER && (h % 3u) == 0u) return 2;   /* 겨울 첫눈 */
    return 0;
}

/* ====================================================================== */
/*  inventory                                                              */
/* ====================================================================== */
int bag_count(const Game *g, int item)
{
    int i, n = 0;
    for (i = 0; i < BAG_SLOTS; i++) if (g->bag_id[i] == (uint8_t)item && item > 0) n += g->bag_cnt[i];
    return n;
}
int bag_free_slots(const Game *g)
{
    int i, n = 0;
    for (i = 0; i < BAG_SLOTS; i++) if (g->bag_id[i] == IT_NONE || g->bag_cnt[i] == 0) n++;
    return n;
}
int bag_add(Game *g, int item, int n)
{
    int i, left = n;
    if (item <= 0 || item >= IT_COUNT || n <= 0) return 0;
    for (i = 0; i < BAG_SLOTS && left > 0; i++) {
        if (g->bag_id[i] == (uint8_t)item && g->bag_cnt[i] < CAP_ITEMS) {
            int add = CAP_ITEMS - g->bag_cnt[i];
            if (add > left) add = left;
            g->bag_cnt[i] = (uint8_t)(g->bag_cnt[i] + add);
            left -= add;
        }
    }
    for (i = 0; i < BAG_SLOTS && left > 0; i++) {
        if (g->bag_id[i] == IT_NONE || g->bag_cnt[i] == 0) {
            int add = left > CAP_ITEMS ? CAP_ITEMS : left;
            g->bag_id[i] = (uint8_t)item;
            g->bag_cnt[i] = (uint8_t)add;
            left -= add;
        }
    }
    return left == 0;
}
int bag_remove(Game *g, int item, int n)
{
    int i, left = n;
    if (item <= 0 || n <= 0) return 0;
    if (bag_count(g, item) < n) return 0;
    for (i = 0; i < BAG_SLOTS && left > 0; i++) {
        if (g->bag_id[i] == (uint8_t)item && g->bag_cnt[i] > 0) {
            int take = g->bag_cnt[i] < left ? g->bag_cnt[i] : left;
            g->bag_cnt[i] = (uint8_t)(g->bag_cnt[i] - take);
            left -= take;
            if (g->bag_cnt[i] == 0) g->bag_id[i] = IT_NONE;
        }
    }
    return left == 0;
}
int bag_add_first_free(Game *g, int item)
{
    int i;
    if (item <= 0 || item >= IT_COUNT) return -1;
    for (i = 0; i < BAG_SLOTS; i++) {
        if (g->bag_id[i] == (uint8_t)item && g->bag_cnt[i] < CAP_ITEMS) {
            g->bag_cnt[i]++;
            return i;
        }
    }
    for (i = 0; i < BAG_SLOTS; i++) {
        if (g->bag_id[i] == IT_NONE || g->bag_cnt[i] == 0) {
            g->bag_id[i] = (uint8_t)item;
            g->bag_cnt[i] = 1;
            return i;
        }
    }
    return -1;
}
int bag_take_slot(Game *g, int slot)
{
    int item;
    if (slot < 0 || slot >= BAG_SLOTS) return 0;
    item = g->bag_id[slot];
    if (g->bag_cnt[slot] > 1) { g->bag_cnt[slot]--; return item; }
    g->bag_id[slot] = IT_NONE;
    g->bag_cnt[slot] = 0;
    return item;
}

int buy_price(const Game *g, int item)
{
    int p = item_price(item);
    if (g->ordinance == ORD_RICH) p = (p * 6) / 5;   /* +20% */
    return p;
}
int sell_price(const Game *g, int item)
{
    int p = item_sell(item);
    if (g->ordinance == ORD_RICH) p = (p * 5) / 4;   /* +25% */
    return p;
}

/* ====================================================================== */
/*  encyclopedia & museum                                                  */
/* ====================================================================== */
int dex_add(Game *g, int item)
{
    int d = item_dex_of(item);
    if (d < 0 || d >= DEX_COUNT) return -1;
    g->dex_seen |= (1ULL << d);
    return d;
}
int donate_item(Game *g, int slot)
{
    int item, d, kind;
    char buf[128];
    if (slot < 0 || slot >= BAG_SLOTS) return 0;
    item = g->bag_id[slot];
    if (item == IT_NONE || g->bag_cnt[slot] == 0) return 0;
    kind = item_kind_of(item);
    if (kind != IK_FISH && kind != IK_BUG && kind != IK_FOSSIL) return 0;
    if (item == IT_FOSSIL_RAW) return 0;
    d = item_dex_of(item);
    if (d < 0 || d >= DEX_COUNT) return 0;
    if (g->dex_done & (1ULL << d)) return 0;
    g->dex_seen |= (1ULL << d);
    g->dex_done |= (1ULL << d);
    bag_take_slot(g, slot);
    if (kind == IK_FOSSIL && !(g->flags & F_CS03)) g->ch2_fossil++;
    if (!(g->flags & F_CS03)) g->ch2_don_done = 1;
    str_copy(buf, "기증 완료! 도감에 기록했어요.");
    game_toast(g, buf);
    game_sfx(g, SFX_CHIME);
    return 1;
}
int appraise_fossil(Game *g, int slot)
{
    int item, sp, pick = -1, i, cand[FOSS_SPECIES], nc = 0;
    char buf[128];
    if (slot < 0 || slot >= BAG_SLOTS) return 0;
    item = g->bag_id[slot];
    if (item != IT_FOSSIL_RAW) return 0;
    for (i = 0; i < FOSS_SPECIES; i++) {
        int d = 24 + i;
        if (!(g->dex_seen & (1ULL << d))) cand[nc++] = i;
    }
    if (nc > 0) pick = cand[rnd(g) % (uint32_t)nc];
    else pick = (int)(rnd(g) % FOSS_SPECIES);
    sp = pick;
    g->bag_id[slot] = (uint8_t)(IT_FOSS0 + sp);
    g->dex_seen |= (1ULL << (24 + sp));
    str_copy(buf, "감정 결과: ");
    str_cat(buf, dex_names[24 + sp]);
    str_cat(buf, "!");
    game_toast(g, buf);
    game_sfx(g, SFX_GOLD);
    return IT_FOSS0 + sp;
}

/* ====================================================================== */
/*  public works projects                                                  */
/* ====================================================================== */
int pwp_is_built(const Game *g, int kind)
{
    int i;
    if (kind < 0 || kind >= PWP_COUNT) return 0;
    if (g->pwp_built & (1u << kind)) return 1;
    for (i = 0; i < PWP_FREE_PLOTS; i++)
        if (g->plot_pwp[i] == (uint8_t)kind) return 1;
    return 0;
}
int plot_has_built(const Game *g, int plot)
{
    int tx, ty, sp;
    pwp_plot_info(plot, &tx, &ty, &sp);
    if (plot < 0 || plot >= PWP_SITE_COUNT) return 0;
    if (plot < PWP_FREE_PLOTS) return g->plot_pwp[plot] != 0xFF;
    return pwp_is_built(g, sp);
}
int plot_offers(int plot, int kinds[5])
{
    if (plot < 0 || plot >= PWP_SITE_COUNT) return 0;
    if (plot == 6) { kinds[0] = PWP_STONEBRIDGE; return 1; }
    if (plot == 7) { kinds[0] = PWP_LIGHTHOUSE; return 1; }
    if (plot == 8) { kinds[0] = PWP_BELL; return 1; }
    kinds[0] = PWP_FOUNTAIN; kinds[1] = PWP_LAMP; kinds[2] = PWP_BENCH;
    kinds[3] = PWP_FLOWERCLOCK; kinds[4] = PWP_CAMP;
    return 5;
}
int pwp_cost(int kind) { return (kind >= 0 && kind < PWP_COUNT) ? pwp_costs[kind] : 0; }

static void add_pwp_particles(Game *g, int wx, int wy)
{
    int k;
    for (k = 0; k < 10; k++) {
        if (g->part_n >= PART_MAX) break;
        g->parts[g->part_n].x = wx + (int)(rnd(g) % 33u) - 16;
        g->parts[g->part_n].y = wy + (int)(rnd(g) % 9u) - 4;
        g->parts[g->part_n].vx = (int)(rnd(g) % 5u) - 2;
        g->parts[g->part_n].vy = -(int)(rnd(g) % 3u);
        g->parts[g->part_n].life = 40 + (int)(rnd(g) % 24u);
        g->parts[g->part_n].col = (k & 1) ? (int)RGB8(255, 224, 120) : (int)RGB8(255, 250, 220);
        g->parts[g->part_n].kind = 1;
        g->part_n++;
    }
}

int build_pwp(Game *g, int plot, int kind)
{
    int tx, ty, sp, cost, i, ok = 0;
    char buf[160];
    if (plot < 0 || plot >= PWP_SITE_COUNT || kind < 0 || kind >= PWP_COUNT) return 0;
    pwp_plot_info(plot, &tx, &ty, &sp);
    if (sp >= 0) {
        if (kind != sp) return 0;
    } else {
        if (g->plot_pwp[plot] != 0xFF) return 0;
        if (kind > PWP_CAMP) return 0;
    }
    if (pwp_is_built(g, kind)) return 0;
    cost = pwp_cost(kind);
    if ((int)g->coins < cost) { game_sfx(g, SFX_ERROR); game_toast(g, "코인이 부족해요!"); return 0; }
    g->coins -= (uint32_t)cost;
    if (plot < PWP_FREE_PLOTS) g->plot_pwp[plot] = (uint8_t)kind;
    else g->pwp_built |= (uint8_t)(1u << kind);
    g->pwp_built |= (uint8_t)(1u << kind);
    if (!(g->flags & F_PWP_FIRST)) {
        g->flags |= F_PWP_FIRST;
        ok = 1;
    }
    str_copy(buf, "공공사업 「");
    str_cat(buf, pwp_names[kind]);
    str_cat(buf, "」 완공! 마을이 더 아름다워졌어요.");
    game_toast(g, buf);
    game_sfx(g, SFX_CHAPTER);
    add_pwp_particles(g, tx * 16 + 8, ty * 16 + 10);
    if (kind == PWP_CAMP && g->camp_visitor < 0) {
        /* first camper arrives right away */
        int c;
        for (i = 0; i < CONS_COUNT; i++) {
            c = (i + 3) % CONS_COUNT;
            if (c == CONS_IEUNG) continue;
            if (!(g->resident_mask & (1u << c))) { g->camp_visitor = (int8_t)c; g->camp_day = (uint8_t)(g->day & 0xFF); break; }
        }
    }
    (void)ok;
    return 1;
}

/* ====================================================================== */
/*  house                                                                  */
/* ====================================================================== */
static const int kHouseCost[3] = { 300, 800, 2000 };
static const char *const kHouseName[4] = { "텐트", "오두막", "넓은 집", "2층 저택" };
const char *house_name(int level) { return kHouseName[nl_clamp(level, 0, 3)]; }
int house_upgrade_cost(int level) { return (level >= 0 && level < 3) ? kHouseCost[level] : 0; }
void upgrade_house(Game *g)
{
    char buf[128];
    int cost;
    if (g->house_level >= 3) { game_toast(g, "이미 2층 저택이에요!"); return; }
    cost = kHouseCost[g->house_level];
    if ((int)g->coins < cost) {
        str_copy(buf, "코인이 부족해요! 필요: ");
        str_cat_int(buf, cost);
        str_cat(buf, "코인");
        game_toast(g, buf);
        game_sfx(g, SFX_ERROR);
        return;
    }
    g->coins -= (uint32_t)cost;
    g->house_level++;
    if (g->house_level >= 3) g->flags |= F_HAS_UPGRADE3;
    str_copy(buf, "집이 「");
    str_cat(buf, kHouseName[g->house_level]);
    str_cat(buf, "」(으)로 증축되었어요!");
    game_toast(g, buf);
    game_sfx(g, SFX_CHAPTER);
}

/* ====================================================================== */
/*  daily cycle: dig spots, weeds, bugs, mail, weather                     */
/* ====================================================================== */
static int pick_grass_tile(const Game *g, int zone, int *tx, int *ty, int tries)
{
    int w = zone_w(zone), h = zone_h(zone), k;
    for (k = 0; k < tries; k++) {
        int x = (int)(rnd((Game *)g) % (uint32_t)w);
        int y = (int)(rnd((Game *)g) % (uint32_t)h);
        if (map_char(g, zone, x, y) == '.') { *tx = x; *ty = y; return 1; }
    }
    /* deterministic fallback scan */
    for (k = 0; k < w * h; k++) {
        int x = k % w, y = (k / w + 5) % h;
        if (map_char(g, zone, x, y) == '.') { *tx = x; *ty = y; return 1; }
    }
    return 0;
}

static int village_spot_busy(const Game *g, int tx, int ty)
{
    int c, s;
    for (c = 0; c < CONS_TOTAL; c++) {
        int nx, ny;
        if (c == CONS_SSANG && !npc_active(g, c)) continue;
        if (c != CONS_BIEUP && npc_zone(g, c) != ZONE_VILLAGE) continue;
        npc_tile(g, c, &nx, &ny);
        if (nx == tx && ny == ty) return 1;
        if (c == CONS_BIEUP) {
            Game tmp = *g;
            tmp.flags &= ~(uint32_t)F_MAIN_OPEN;
            npc_tile(&tmp, CONS_BIEUP, &nx, &ny);
            if (nx == tx && ny == ty) return 1;
        }
    }
    for (s = 0; s < struct_count_zone(ZONE_VILLAGE); s++) {
        const StructDef *sd = struct_get(g, ZONE_VILLAGE, s);
        if (sd && ((sd->door_tx == tx && sd->door_ty == ty) || (sd->kind == STR_PLAYERHOUSE && sd->tx == tx && sd->ty == ty))) return 1;
    }
    for (s = 0; s < PWP_SITE_COUNT; s++) {
        int px, py, k;
        pwp_plot_info(s, &px, &py, &k);
        if (px == tx && py == ty) return 1;
        if (s == 6 && tx >= 16 && tx <= 19 && py == ty) return 1;
    }
    return 0;
}

void day_spawn_spots(Game *g)
{
    int i, tx, ty, tries;
    g->dig_n = 0;
    for (i = 0; i < DIGSPOT_MAX; i++) {
        int dup = 1;
        for (tries = 0; tries < 60 && dup; tries++) {
            dup = 0;
            if (!pick_grass_tile(g, ZONE_VILLAGE, &tx, &ty, 20)) break;
            { int k; for (k = 0; k < g->dig_n; k++) if (g->digspots[k].tx == tx && g->digspots[k].ty == ty) dup = 1; }
            if (village_spot_busy(g, tx, ty)) dup = 1;
        }
        if (dup) break;
        g->digspots[g->dig_n].tx = (uint8_t)tx; g->digspots[g->dig_n].ty = (uint8_t)ty;
        g->digspots[g->dig_n].on = 1; g->dig_n++;
    }
    g->weed_n = 0;
    if (g->ordinance != ORD_BEAUTY) {
        for (i = 0; i < WEED_MAX; i++) {
            int dup = 1;
            for (tries = 0; tries < 40 && dup; tries++) {
                int k;
                dup = 0;
                if (!pick_grass_tile(g, ZONE_VILLAGE, &tx, &ty, 20)) break;
                for (k = 0; k < g->weed_n; k++) if (g->weeds[k].tx == tx && g->weeds[k].ty == ty) dup = 1;
                if (village_spot_busy(g, tx, ty)) dup = 1;
            }
            if (dup) break;
            g->weeds[g->weed_n].tx = (uint8_t)tx; g->weeds[g->weed_n].ty = (uint8_t)ty;
            g->weeds[g->weed_n].on = 1; g->weed_n++;
        }
    }
}

static int pick_bug_species(Game *g, int zone, int tx, int ty)
{
    int phase = day_phase(g->day_time), season = season_of(g);
    int palm_near = 0, dx, dy;
    static const uint8_t spring_t[5] = { 0, 1, 9, 2, 3 };
    static const uint8_t summer_t[6] = { 4, 4, 7, 10, 8, 2 };
    static const uint8_t autumn_t[5] = { 5, 7, 1, 3, 0 };
    static const uint8_t winter_t[4] = { 9, 3, 1, 9 };
    if (zone == ZONE_ISLAND) {
        for (dy = -1; dy <= 1; dy++) for (dx = -1; dx <= 1; dx++)
            if (map_char(g, zone, tx + dx, ty + dy) == 'T') palm_near = 1;
        if (palm_near && (rnd(g) % 100u) < 65u) return 11;  /* 야자수 딱정벌레 */
    }
    if (phase == TIME_NIGHT) {
        int r = (int)(rnd(g) % 10u);
        if (g->ordinance == ORD_NIGHT && r < 8) return (r < 5) ? 6 : 10;
        if (r < 6) return 6;   /* 반딧불이 */
        if (r < 8) return 5;
        return 8;
    }
    if (season == SEASON_SPRING) return spring_t[rnd(g) % 5u];
    if (season == SEASON_SUMMER) return summer_t[rnd(g) % 6u];
    if (season == SEASON_AUTUMN) return autumn_t[rnd(g) % 5u];
    return winter_t[rnd(g) % 4u];
}

void spawn_bugs(Game *g)
{
    int i, w = zone_w((int)g->zone), h = zone_h((int)g->zone), tries;
    g->bug_n = 0;
    for (i = 0; i < BUG_MAX; i++) {
        int tx = 0, ty = 0, found = 0;
        for (tries = 0; tries < 80 && !found; tries++) {
            tx = (int)(rnd(g) % (uint32_t)w);
            ty = (int)(rnd(g) % (uint32_t)h);
            if (map_char(g, (int)g->zone, tx, ty) == '.') found = 1;
        }
        if (!found) break;
        g->bugs[i].x = (int16_t)(tx * 16 + 8);
        g->bugs[i].y = (int16_t)(ty * 16 + 12);
        g->bugs[i].sp = (uint8_t)pick_bug_species(g, (int)g->zone, tx, ty);
        g->bugs[i].alive = 1;
        g->bugs[i].dir = (uint8_t)(rnd(g) & 3u);
        g->bugs[i].hop = (uint8_t)(rnd(g) % 60u);
        g->bug_n++;
    }
}

static void mail_add(Game *g, int cons, int tmpl, int gift)
{
    int i;
    if (g->mail_n >= MAIL_MAX) {
        for (i = 0; i < MAIL_MAX - 1; i++) g->mail[i] = g->mail[i + 1];
        g->mail_n = MAIL_MAX - 1;
    }
    g->mail[g->mail_n].cons = (uint8_t)cons;
    g->mail[g->mail_n].tmpl = (uint8_t)tmpl;
    g->mail[g->mail_n].gift = (uint8_t)gift;
    g->mail[g->mail_n].read = 0;
    g->mail_n++;
}

void deliver_mail(Game *g)
{
    static const uint8_t gifts[4] = { IT_APPLE, IT_FLOWER, IT_COOKIE, IT_PEAR };
    if (g->letter_pending) {
        int gift = gifts[rnd(g) % 4u];
        g->letter_pending = 0;
        mail_add(g, g->outbox_cons, g->outbox_tmpl, gift);
        resident_photo_gain(g, g->outbox_cons, 1);
        game_toast(g, "답장이 도착했어요! 우체국의 편지함을 확인하세요.");
    }
}

void do_sleep(Game *g)
{
    int i;
    char buf[128];
    g->day = (uint16_t)(g->day + 1u);
    g->day_time = 0;
    g->talked_today = 0;
    g->gift_today = 0;
    /* flowers grow when watered */
    for (i = 0; i < BED_MAX; i++) {
        if (g->fl_state[i] >= 1 && g->fl_state[i] < 3) {
            if (g->fl_water[i] || g->ordinance == ORD_BEAUTY) {
                g->fl_state[i]++;
                g->fl_water[i] = 0;
            }
        } else if (g->ordinance == ORD_BEAUTY && g->fl_state[i] == 0 && (rnd(g) % 3u) == 0u) {
            g->fl_state[i] = 3;   /* 아름다운 마을: 꽃 자동 번식 */
            g->fl_color[i] = (uint8_t)(rnd(g) % 4u);
        }
    }
    deliver_mail(g);
    day_spawn_spots(g);
    spawn_bugs(g);
    /* campsite visitor roll */
    g->camp_visitor = -1;
    if (pwp_is_built(g, PWP_CAMP)) {
        int c, start = (int)(rnd(g) % CONS_COUNT), k;
        for (k = 0; k < CONS_COUNT; k++) {
            c = (start + k) % CONS_COUNT;
            if (c == CONS_IEUNG) continue;
            if (!(g->resident_mask & (1u << c))) {
                g->camp_visitor = (int8_t)c;
                g->camp_day = (uint8_t)(g->day & 0xFF);
                break;
            }
        }
    }
    str_copy(buf, "다음 날 아침이 밝았어요! (");
    str_cat_int(buf, (int)g->day + 1);
    str_cat(buf, "일차 · ");
    str_cat(buf, season_name(season_of(g)));
    str_cat(buf, ")");
    game_toast(g, buf);
    game_sfx(g, SFX_SAVE);
}

/* ====================================================================== */
/*  town rating                                                            */
/* ====================================================================== */
int flowers_bloomed(const Game *g)
{
    int i, n = 0;
    for (i = 0; i < BED_MAX; i++) if (g->fl_state[i] == 3) n++;
    return n;
}
int resident_count(const Game *g)
{
    return popcount16((unsigned)(g->resident_mask & 0x3FFFu));
}
static int active_count(const Game *g)
{
    return popcount16((unsigned)g->resident_mask) + 1;   /* + ㅇ 이응이 (staff) */
}
int town_score(const Game *g)
{
    int s = 0, i, tot = 0, cnt = 0, pwp = 0, fl, dex;
    for (i = 0; i < PWP_COUNT; i++) if (pwp_is_built(g, i)) pwp++;
    s += pwp * 12;
    fl = flowers_bloomed(g);
    if (fl > 30) fl = 30;
    s += fl;
    s += 8;                                      /* 마을의 나무들 */
    if (g->weed_n == 0) s += 8;
    s += ((int)g->mart_tier - 1) * 8;
    for (i = 0; i < CONS_TOTAL; i++) {
        if (!npc_active(g, i)) continue;
        tot += g->friendliness[i];
        cnt++;
    }
    if (cnt > 0) s += (tot * 4) / cnt;
    s += active_count(g) * 2;
    s += (int)g->house_level * 5;
    dex = popcount64(g->dex_done) / 4;
    if (dex > 9) dex = 9;
    s += dex;
    if (g->ordinance != ORD_NONE) s += 4;
    return s;
}
int stars_of(const Game *g)
{
    int s = town_score(g);
    if (s >= 160) return 5;
    if (s >= 105) return 4;
    if (s >= 65) return 3;
    if (s >= 30) return 2;
    return 1;
}

/* ====================================================================== */
/*  residents and move-ins                                                 */
/* ====================================================================== */
int npc_active(const Game *g, int cons)
{
    if (cons < 0 || cons >= CONS_TOTAL) return 0;
    if (cons == CONS_IEUNG) return 1;                 /* 촌장 비서 · 사무소 상주 */
    return (g->resident_mask & (1u << cons)) != 0;
}

static void queue_movein(Game *g, int cons)
{
    int i;
    for (i = 0; i < g->movein_n; i++) if (g->movein_q[i] == cons) return;
    if (g->movein_n >= CONS_TOTAL) return;
    g->movein_q[g->movein_n++] = (uint8_t)cons;
    g->movein_total++;
}

static void sync_residents_raw(Game *g)
{
    uint16_t add = 0, nb;
    int c;
    if (g->flags & F_CS04) add |= (1u << CONS_RIEUL);
    if (g->flags & F_CROSS_SEEN) add |= (1u << CONS_MIEUM) | (1u << CONS_SIOT);
    if (g->chapter >= 5) add |= (1u << CONS_CHIEUT) | (1u << CONS_TIEUT);
    if (g->flags & F_CAFE_DONE) add |= (1u << CONS_GIYEOK) | (1u << CONS_HIEUH);
    if (stars_of(g) >= 3) add |= (1u << CONS_DIGEUT);
    if (g->flags & F_CS07) add |= (1u << CONS_KIEUK);
    if (g->flags & F_ISLAND_OPEN) add |= (1u << CONS_PIEUP);
    if (g->flags & F_SSANG) add |= (1u << CONS_SSANG);
    add |= g->recruit_mask;
    add &= (uint16_t)~((1u << CONS_IEUNG));   /* ㅇ never uses a house bit */
    add &= 0x7FFFu;
    nb = (uint16_t)(add & ~g->resident_mask);
    if (!nb) return;
    g->resident_mask |= nb;
    for (c = 0; c < CONS_TOTAL; c++) if (nb & (1u << c)) queue_movein(g, c);
}
void sync_residents(Game *g) { sync_residents_raw(g); }

int resident_photo_gain(Game *g, int cons, int amount)
{
    int before;
    char buf[128];
    if (cons < 0 || cons >= CONS_TOTAL) return 0;
    before = g->friendliness[cons];
    if (before >= 5) return 0;
    g->friendliness[cons] = (uint8_t)nl_clamp(before + amount, 0, 5);
    if (g->friendliness[cons] >= 5 && !(g->photo_mask & (1u << cons))) {
        g->photo_mask |= (uint16_t)(1u << cons);
        mail_add(g, cons, 3, IT_NONE);
        str_copy(buf, "하트 5! ");
        str_cat(buf, cons_name[cons]);
        str_cat(buf, "의 소중한 사진을 받았어요!");
        game_toast(g, buf);
        game_sfx(g, SFX_GOLD);
    }
    return (int)g->friendliness[cons] - before;
}

/* ====================================================================== */
/*  fishing                                                                */
/* ====================================================================== */
int catch_fish_result(Game *g)
{
    int phase = day_phase(g->day_time);
    int r = (int)(rnd(g) % 100u);
    if (g->zone == ZONE_ISLAND || g->fish_from_island) {
        int night = (phase == TIME_NIGHT || phase == TIME_SUNSET);
        if (g->ordinance == ORD_NIGHT && night) r = (r * 3) / 4;   /* rare boost */
        if (night) {
            if (r < 22) return IT_FISH9;    /* 황금 420 상어 */
            if (r < 62) return IT_FISH10;   /* -2어 */
            return IT_FISH11;               /* -4어 */
        }
        if (r < 10) return IT_FISH9;
        if (r < 50) return IT_FISH10;
        return IT_FISH11;
    }
    if (phase == TIME_MORNING) {
        if (r < 25) return IT_FISH8;   /* 연어 */
        if (r < 50) return IT_FISH2;   /* 잉어 */
        if (r < 70) return IT_FISH0;
        if (r < 85) return IT_FISH1;
        if (r < 95) return IT_FISH3;
        return IT_FISH6;
    }
    if (phase == TIME_DAY) {
        if (r < 22) return IT_FISH0;
        if (r < 42) return IT_FISH1;
        if (r < 56) return IT_FISH6;
        if (r < 74) return IT_FISH2;
        if (r < 88) return IT_FISH3;
        return IT_FISH7;
    }
    if (phase == TIME_SUNSET) {
        if (r < 28) return IT_FISH7;   /* 농어 */
        if (r < 52) return IT_FISH2;
        if (r < 72) return IT_FISH0;
        if (r < 88) return IT_FISH4;
        return IT_FISH1;
    }
    /* night */
    if (g->ordinance == ORD_NIGHT) { if (r < 70) return IT_FISH5; }
    if (r < 36) return IT_FISH4;   /* 메기 */
    if (r < 68) return IT_FISH5;   /* 장어 */
    if (r < 86) return IT_FISH0;
    return IT_FISH1;
}

/* ====================================================================== */
/*  island tours                                                           */
/* ====================================================================== */
void start_tour(Game *g, int kind)
{
    int i;
    g->tour_kind = kind;
    g->tour_frames = 1800;   /* 30 s */
    g->tour_catches = 0;
    if (kind == 2) {
        /* fossil tour: scatter 3 fresh dig spots on the island grass */
        int w = ISLAND_W, h = ISLAND_H;
        g->dig_n = 0;
        for (i = 0; i < DIGSPOT_MAX; i++) {
            int tries, tx = 0, ty = 0, found = 0, dup = 1, k;
            for (tries = 0; tries < 80 && (dup || !found); tries++) {
                tx = (int)(rnd(g) % (uint32_t)w); ty = (int)(rnd(g) % (uint32_t)h);
                found = map_char(g, ZONE_ISLAND, tx, ty) == '.';
                dup = 0;
                for (k = 0; k < g->dig_n; k++) if (g->digspots[k].tx == tx && g->digspots[k].ty == ty) dup = 1;
            }
            if (!found) break;
            g->digspots[g->dig_n].tx = (uint8_t)tx; g->digspots[g->dig_n].ty = (uint8_t)ty;
            g->digspots[g->dig_n].on = 1; g->dig_n++;
        }
    } else if (kind == 1) {
        spawn_bugs(g);
    }
    game_toast(g, "투어 시작! 30초 안에 2개를 모으세요!");
    game_sfx(g, SFX_CHAPTER);
}
void finish_tour(Game *g, int kind)
{
    char buf[128];
    g->tour_kind = -1;
    g->tour_frames = 0;
    g->medals++;
    if (kind == 0) g->flags |= F_TOUR_FISH;
    else if (kind == 1) g->flags |= F_TOUR_BUG;
    else if (kind == 2) g->flags |= F_TOUR_FOSSIL;
    g->tours_done_mask |= (uint16_t)(1u << kind);
    str_copy(buf, "투어 완료! 메달 +1 (모은 메달 ");
    str_cat_int(buf, (int)g->medals);
    str_cat(buf, "개)");
    game_toast(g, buf);
    game_sfx(g, SFX_GOLD);
}

/* ====================================================================== */
/*  cafe part-time                                                         */
/* ====================================================================== */
static void roll_cafe_order(Game *g)
{
    int i;
    for (i = 0; i < 3; i++) { g->cafe_order[i] = (int)(rnd(g) % 3u); g->cafe_pick[i] = 0; }
    g->cafe_fb = 0;
    g->cafe_fb_frames = 0;
}
void start_cafe_session(Game *g)
{
    g->cafe_cust = 0;
    roll_cafe_order(g);
    g->cafe_served = g->cafe_served;   /* keep accumulated serves */
    g->bot_mode = BOT_CAFE;
    game_sfx(g, SFX_OPEN);
}
void cafe_serve(Game *g)
{
    char buf[128];
    int i;
    for (i = 0; i < 3; i++) if (g->cafe_pick[i] != g->cafe_order[i]) break;
    if (i == 3) {
        g->coins += 60;
        g->cafe_total++;
        g->cafe_served++;
        g->cafe_fb = 1;
        g->cafe_fb_frames = 90;
        game_sfx(g, SFX_BUY);
        if (g->chapter == 5 && !(g->flags & F_CAFE_DONE) && g->cafe_served >= 3) {
            g->bot_mode = BOT_HUD;
            game_start_cutscene(g, 6);
            return;
        }
        g->cafe_cust = (g->cafe_cust + 1) % 3;
        roll_cafe_order(g);
        g->cafe_fb = 1;
        g->cafe_fb_frames = 60;
    } else {
        g->cafe_fb = 2;
        g->cafe_fb_frames = 90;
        game_sfx(g, SFX_ERROR);
        str_copy(buf, "앗, 손님 취향과 달라요! 다시 맞춰 보세요.");
        game_toast(g, buf);
    }
}

/* ====================================================================== */
/*  letters                                                                */
/* ====================================================================== */
void send_letter(Game *g, int cons, int tmpl)
{
    g->outbox_cons = (uint8_t)cons;
    g->outbox_tmpl = (uint8_t)tmpl;
    g->letter_pending = 1;
    g->flags |= F_LETTER_SENT;
    game_toast(g, "편지를 보냈어요! 내일 아침 답장이 도착할 거예요.");
    game_sfx(g, SFX_CHIME);
}

/* ====================================================================== */
/*  johab relics                                                           */
/* ====================================================================== */
static void grant_relic(Game *g, int idx)
{
    char buf[128];
    if (idx < 0 || idx >= RELIC_COUNT) return;
    if (g->relic_mask & (1u << idx)) return;
    g->relic_mask |= (uint8_t)(1u << idx);
    g->dex_seen |= (1ULL << (32 + idx));
    g->dex_done |= (1ULL << (32 + idx));
    str_copy(buf, "조합 유물 「");
    str_cat(buf, dex_names[32 + idx]);
    str_cat(buf, "」 획득! (");
    str_cat_int(buf, popcount16(g->relic_mask & 0x0F));
    str_cat(buf, "/4)");
    game_toast(g, buf);
    game_sfx(g, SFX_GOLD);
}
void check_relics(Game *g)
{
    if (g->chapter < 8 || (g->flags & F_RELIC_SPECIAL)) return;
    if (!(g->relic_mask & 1u) && g->relic_fish_cnt >= 3) grant_relic(g, 0);
    if (!(g->relic_mask & 2u) && g->relic_dig_cnt >= 2) grant_relic(g, 1);
    if (!(g->relic_mask & 8u) && (g->flags & F_RELIC_TALK)) grant_relic(g, 3);
}
void grant_relic_exchange(Game *g, int idx)
{
    /* island medal exchange (달빛 한지) */
    if (idx == 2 && !(g->relic_mask & 4u) && g->medals >= 2 && g->chapter >= 8) {
        g->medals = (uint16_t)(g->medals - 2);
        grant_relic(g, 2);
    }
}
void grant_relic_talk(Game *g)
{
    g->flags |= F_RELIC_TALK;
    check_relics(g);
}

/* ====================================================================== */
/*  CS11 choice: permanent mayor title & post-game thank-you lines         */
/* ====================================================================== */
const char *mayor_title(const Game *g)
{
    if (!(g->flags & F_BELL_DONE)) return "새 촌장";
    return g->cs_branch ? "수평선의 등대지기" : "행복을 가꾸는 촌장";
}

static const char *const kThanksHappy[CONS_TOTAL] = {
    "종소리가 돌아온 뒤로 내 마음도 환해졌네. 행복을 가꾸는 촌장, 참 좋은 이름이야.",
    "행복을 가꾸는 촌장님! 오늘 마을 가득 웃음꽃이 폈어요. 고마워요!",
    "행복을 가꾸는 촌장님 덕분에 달리기가 더 신나요! 한 바퀴 더 달릴래요!",
    "소문 났어요! 행복을 가꾸는 촌장님 이야기로 마을이 들썩들썩!",
    "행복을 가꾸는 촌장님, 오늘 간식 한 봉지 드릴게요! 행복은 나눌수록 커지니까요!",
    "행복을 가꾸는 촌장님의 이야기를 박물관에 기록해 두었어요. 마을의 자랑입니다.",
    "행복을 가꾸는 촌장님, 오늘 스타일은 '행복 빛깔'이네요! 정말 잘 어울려요!",
    "행복을 가꾸는 촌장님! 마을 일지에 오늘도 웃음이 가득 적혔어요.",
    "히히, 행복을 가꾸는 촌장님이라니! 이름만 들어도 신나요!",
    "행복을 가꾸는 촌장님께 오늘도 팬레터가 왔어요! 마을이 행복으로 배달 중!",
    "행복을 가꾸는 촌장님과 함께라면 마라톤도 두 배로 즐거워요!",
    "행복을 가꾸는 촌장님, 오늘 커피는 제가 특별히 달콤하게 내렸어요!",
    "바다가 잔잔해요. 행복을 가꾸는 촌장님 덕분에 바람도 부드러워요!",
    "흥… 아니, 행복을 가꾸는 촌장 덕분에 내 마음도 폈네. 고맙다.",
    "행복을 가꾸는 촌장님! ㅂ이 두 번 겹쳐서 기쁨도 두 배예요!"
};
static const char *const kThanksSea[CONS_TOTAL] = {
    "수평선의 등대지기라니… 옛 종지기로서 이보다 영광은 없네. 오늘도 바다가 고와.",
    "수평선의 등대지기 촌장님 덕분에 마을이 잔잔해요! 파도 소리가 자장가 같아요!",
    "등대지기 촌장님! 해변을 달리면 불빛이 따라오는 것 같아요!",
    "수평선의 등대지기 촌장님 이야기라면 밤새도 얘기할 수 있어요!",
    "등대지기 촌장님, 바다 냄새 나는 간식 사 왔어요! 한입 하실래요?",
    "수평선의 등대지기 촌장님의 기록을 박물관에 남겼어요. 바다의 친구, 위대한 이름입니다.",
    "등대지기 촌장님, 오늘은 파도 빛깔 옷이에요! 바다와 정말 잘 어울려요!",
    "수평선의 등대지기 촌장님! 오늘도 바다가 무사하길 함께 빌어요.",
    "히히, 등대지기 촌장님이야말로 바다의 장난꾸러기 같아요?",
    "수평선의 등대지기 촌장님께 바다가 보낸 편지가 왔어요!",
    "등대지기 촌장님, 해변 달리기는 최고죠! 바람이 응원해요!",
    "수평선의 등대지기 촌장님, 오늘 커피에는 바다 소금 한 꼬집이에요!",
    "바다의 모든 배가 무사하길 빌어 주신 촌장님… 수평선의 등대지기님, 바다와 제가 고마워해요!",
    "…등대지기 촌장 덕에 밤바다가 따뜻하구먼. 고맙네.",
    "수평선의 등대지기 촌장님과 함께라면 420마리 물고기도 배 수 있지! 아, 420마리가 아니라 ㅃ… 농담이야!"
};
const char *thanks_line(const Game *g, int cons)
{
    if (cons < 0 || cons >= CONS_TOTAL) return 0;
    if (!(g->flags & F_BELL_DONE)) return 0;
    if (g->cs_branch == 0) {
        if (cons != CONS_IEUNG && npc_zone(g, cons) == ZONE_VILLAGE) return kThanksHappy[cons];
        return 0;
    }
    /* branch 1: the ferryman, or any village friend met on the southern beach */
    if (cons == CONS_PIEUP) return kThanksSea[cons];
    if (npc_zone(g, cons) == ZONE_VILLAGE && cons != CONS_IEUNG && g->zone == ZONE_VILLAGE && (g->py >> 4) >= 17)
        return kThanksSea[cons];
    return 0;
}

/* ====================================================================== */
/*  misc helpers                                                           */
/* ====================================================================== */
void give_tools(Game *g)
{
    g->flags |= F_TOOLS;
    g->tool = TOOL_ROD;
    game_toast(g, "도구 4종을 받았어요! 낚싯대 · 잠자리채 · 삽 · 물뿌리개 (L/R로 교체)");
    game_sfx(g, SFX_CHAPTER);
}

void player_color_rgb(int color, uint8_t *r, uint8_t *gg, uint8_t *b)
{
    int c = nl_clamp(color, 0, PC_COUNT - 1);
    if (r) *r = player_color_rgb_tbl[c][0];
    if (gg) *gg = player_color_rgb_tbl[c][1];
    if (b) *b = player_color_rgb_tbl[c][2];
}

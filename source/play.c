/*
 * play.c - PICKLE FOREST: NEW LEAF DS interaction, dialogue, chapters,
 * panels and the main update loop.
 */
#include <string.h>
#include "game.h"

/* ------------------------------------------------------------ helpers --- */
static uint32_t prnd(Game *g)
{
    uint32_t x = g->rng ? g->rng : 0x4200C0DEu;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    g->rng = x ? x : 0x4200C0DEu;
    return g->rng;
}
static void s_copy(char *dst, int cap, const char *src)
{
    int n = 0;
    if (!dst || cap <= 0) return;
    if (!src) { dst[0] = 0; return; }
    while (*src && n < cap - 1) {
        int len = nl_seq_len(src);
        if (n + len > cap - 1) break;
        while (len--) dst[n++] = *src++;
    }
    dst[n] = 0;
}
static void s_cat(char *dst, int cap, const char *src)
{
    int n = 0;
    if (!dst || cap <= 0) return;
    while (dst[n] && n < cap) n++;
    if (n >= cap - 1) return;
    while (*src && n < cap - 1) {
        int len = nl_seq_len(src);
        if (n + len > cap - 1) break;
        while (len--) dst[n++] = *src++;
    }
    dst[n] = 0;
}
static void s_cat_int(char *dst, int cap, int v)
{
    char tmp[12];
    int n = 0;
    unsigned int u;
    char one[2];
    one[1] = 0;
    if (v < 0) { s_cat(dst, cap, "-"); u = (unsigned int)(-v); }
    else u = (unsigned int)v;
    if (u == 0) tmp[n++] = '0';
    while (u > 0 && n < 11) { tmp[n++] = (char)('0' + (u % 10)); u /= 10; }
    while (n > 0) { one[0] = tmp[--n]; s_cat(dst, cap, one); }
}
static int hit(const GameInput *in, int x, int y, int w, int h)
{
    return in->touch_down && in->tx >= x && in->tx < x + w && in->ty >= y && in->ty < y + h;
}
int list_top(int sel, int count, int rows)
{
    int top = 0;
    if (count <= rows) return 0;
    top = sel - rows / 2;
    if (top < 0) top = 0;
    if (top > count - rows) top = count - rows;
    return top;
}
static int pop16(unsigned v) { int n = 0; while (v) { n += (int)(v & 1u); v >>= 1; } return n; }

void game_sfx(Game *g, int id)
{
    if (!(g->flags & F_SOUND)) return;
    if (g->sfx_n < 8) g->sfx[g->sfx_n++] = (uint8_t)id;
}
void game_toast(Game *g, const char *text)
{
    s_copy(g->toast, (int)sizeof(g->toast), text);
    g->toast_frames = 200;
}
void game_banner(Game *g, const char *text)
{
    s_copy(g->chapter_banner, (int)sizeof(g->chapter_banner), text);
    g->chapter_banner_frames = 220;
}

void game_set_save_available(Game *g, int ok) { g->save_available = ok; }
void game_save_done(Game *g, int ok, int manual)
{
    g->save_request = 0;
    g->save_dirty = 0;
    g->save_manual = 0;
    if (ok) game_sfx(g, SFX_SAVE);
    if (manual) game_toast(g, ok ? "저장 완료! (pickle_newleaf.sav)" : "저장할 수 없어요 (RAM 모드)");
}

/* -------------------------------------------------------- lifecycle ----- */
void game_init(Game *g)
{
    int i;
    memset(g, 0, sizeof(*g));
    g->rng = 0x4200C0DEu;
    g->state = ST_TITLE;
    g->bot_mode = BOT_HUD;
    g->chapter = 1;
    g->zone = ZONE_VILLAGE;
    g->mart_tier = 1;
    g->house_level = 0;
    g->camp_visitor = -1;
    g->tour_kind = -1;
    g->flags = F_SOUND;
    g->title_sel = 0;
    for (i = 0; i < PWP_FREE_PLOTS; i++) g->plot_pwp[i] = 0xFF;
    for (i = 0; i < HOUSE_SLOTS; i++) g->house_furn[i] = 0xFF;
    for (i = 0; i < BED_MAX; i++) g->fl_color[i] = (uint8_t)(i & 3);
    s_copy(g->player_name, (int)sizeof(g->player_name), "촌장");
    s_copy(g->town_name, (int)sizeof(g->town_name), "피클의 숲");
    g->day_time = 300;
    zone_spawn(ZONE_VILLAGE, &g->px, &g->py);
    g->cam_x_q8 = g->px << 8;
    g->camera_snap = 1;
}

void game_new_game(Game *g)
{
    int bonus = 0;
    g->state = ST_PLAY;
    g->chapter = 1;
    g->flags = F_SOUND;
    g->zone = ZONE_VILLAGE;
    g->day = 0;
    g->day_time = 240;
    g->bank = 0;
    g->pdir = 0;
    g->tool = TOOL_ROD;
    g->player_color = PC_YELLOW;
    g->hat = 0; g->shirt = 0; g->glasses = 0;
    g->house_level = 0;
    g->mart_tier = 1;
    g->ordinance = ORD_NONE;
    g->resident_mask = (uint16_t)INITIAL_RESIDENT_MASK;
    g->recruit_mask = 0;
    g->pwp_built = 0;
    g->relic_mask = 0;
    g->medals = 0;
    g->dex_seen = 0; g->dex_done = 0;
    g->photo_mask = 0; g->greet_mask = 0; g->met_mask = 0;
    g->movein_n = 0; g->movein_total = 0; g->movein_show_frames = 0;
    g->talked_today = 0; g->gift_today = 0;
    g->cafe_served = 0; g->cafe_total = 0; g->tours_done_mask = 0;
    g->ch2_fish = 0; g->ch2_bug = 0; g->ch2_fossil = 0; g->ch2_don_done = 0;
    g->relic_fish_cnt = 0; g->relic_dig_cnt = 0;
    g->cs_branch = 0;
    g->mail_n = 0; g->letter_pending = 0; g->cmail_cons = 0; g->cmail_tmpl = 0; g->cmail_gift = 0;
    g->camp_visitor = -1; g->camp_day = 0;
    {
        int i;
        for (i = 0; i < BAG_SLOTS; i++) { g->bag_id[i] = IT_NONE; g->bag_cnt[i] = 0; }
        for (i = 0; i < BED_MAX; i++) { g->fl_state[i] = 0; g->fl_water[i] = 0; g->fl_color[i] = (uint8_t)(i & 3); }
        for (i = 0; i < HOUSE_SLOTS; i++) g->house_furn[i] = 0xFF;
        g->house_rot = 0;
        for (i = 0; i < PWP_FREE_PLOTS; i++) g->plot_pwp[i] = 0xFF;
        for (i = 0; i < FRUIT_TREE_COUNT; i++) g->fruit_day[i] = 0xFF;
        for (i = 0; i < CONS_TOTAL; i++) g->friendliness[i] = 0;
    }
    /* read-only cross-game bonus */
    if (g->pet.linked) { bonus += 420; g->flags |= F_SEEN_PETLINK; }
    if (g->forest.linked) { bonus += 420; g->flags |= F_SEEN_FORESTLINK; }
    g->coins = (uint32_t)(100 + bonus);
    s_copy(g->player_name, (int)sizeof(g->player_name), "촌장");
    s_copy(g->town_name, (int)sizeof(g->town_name), "피클의 숲");
    zone_spawn(ZONE_VILLAGE, &g->px, &g->py);
    g->cam_x_q8 = g->px << 8;
    g->camera_snap = 1;
    day_spawn_spots(g);
    spawn_bugs(g);
    g->movein_total = resident_count(g);
    game_start_cutscene(g, 1);
}

int game_continue(Game *g)
{
    if (!g->save_loaded) return 0;
    g->state = ST_PLAY;
    g->bot_mode = BOT_HUD;
    g->dlg.active = 0;
    g->cs.active = 0;
    g->cam_x_q8 = g->px << 8;
    g->camera_snap = 1;
    day_spawn_spots(g);
    spawn_bugs(g);
    game_sfx(g, SFX_OPEN);
    return 1;
}

/* ---------------------------------------------------------- dialogue ---- */
static void dlg_set_text(Dialogue *d, const char *text)
{
    s_copy(d->text, (int)sizeof(d->text), text ? text : "");
    d->text_len = nl_utf8_count(d->text);
    d->shown = 0;
}
static void dlg_set_name(Dialogue *d, int speaker)
{
    if (speaker >= 0 && speaker < CONS_TOTAL) s_copy(d->name, (int)sizeof(d->name), cons_name[speaker]);
    else s_copy(d->name, (int)sizeof(d->name), speaker == -1 ? "" : "");
}
void game_start_dialogue(Game *g, int speaker, int expr, const char *text, int action, int arg)
{
    Dialogue *d = &g->dlg;
    memset(d, 0, sizeof(*d));
    d->active = 1;
    d->speaker = speaker;
    d->expr = expr;
    dlg_set_name(d, speaker);
    dlg_set_text(d, text);
    d->action = action;
    d->arg = arg;
    d->nchoice = 0;
    d->sel = 0;
    d->frames = 0;
    g->bot_mode = BOT_DIALOGUE;
}
static void dlg_load_page(Game *g, int idx)
{
    Dialogue *d = &g->dlg;
    const ScriptPage *pg = &d->script[idx];
    int i;
    d->script_idx = idx;
    d->speaker = pg->speaker;
    d->expr = pg->expr;
    dlg_set_name(d, pg->speaker);
    dlg_set_text(d, pg->text);
    d->nchoice = pg->nchoice;
    d->sel = 0;
    for (i = 0; i < pg->nchoice && i < DLG_MAX_CHOICE; i++)
        s_copy(d->choice[i], DLG_CHOICE_CAP, pg->choice[i] ? pg->choice[i] : "");
    d->action = pg->action;
    d->arg = pg->arg;
    d->frames = 0;
    d->active = 1;
    g->bot_mode = BOT_DIALOGUE;
}
void game_start_script(Game *g, const ScriptPage *pages, int n, int end_action, int end_arg)
{
    Dialogue *d = &g->dlg;
    int sp = (n > 0 && pages) ? pages[0].speaker : -1;
    int ex = (n > 0 && pages) ? pages[0].expr : 0;
    memset(d, 0, sizeof(*d));
    d->script = pages;
    d->script_len = n;
    d->script_idx = 0;
    d->script_end_action = end_action;
    d->script_end_arg = end_arg;
    d->speaker = sp;
    d->expr = ex;
    dlg_set_name(d, sp);
    if (n > 0 && pages) {
        int i;
        dlg_set_text(d, pages[0].text);
        d->nchoice = pages[0].nchoice;
        for (i = 0; i < pages[0].nchoice && i < DLG_MAX_CHOICE; i++)
            s_copy(d->choice[i], DLG_CHOICE_CAP, pages[0].choice[i] ? pages[0].choice[i] : "");
        d->action = pages[0].action;
        d->arg = pages[0].arg;
    }
    d->active = 1;
    g->bot_mode = BOT_DIALOGUE;
}
void dlg_button_rect(int n, int idx, int *x, int *y, int *w, int *h)
{
    int bh = (n >= 4) ? 20 : 24;
    int gap = 2;
    int total = n * (bh + gap) - gap;
    int y0 = 190 - total;
    if (x) *x = 10;
    if (y) *y = y0 + idx * (bh + gap);
    if (w) *w = 236;
    if (h) *h = bh;
}



static void update_dialogue(Game *g, const GameInput *in)
{
    Dialogue *d = &g->dlg;
    int kd = in->keys_down, i;
    d->frames++;
    if (d->shown < d->text_len) {
        int per = 2;
        if ((d->frames % per) == 0) {
            d->shown++;
            if ((d->shown % 3) == 0 || d->text_len <= 12) {
                game_sfx(g, SFX_TALK);
                g->talk_pitch = 420 + (d->speaker >= 0 ? d->speaker * 26 : 0);
            }
        }
    }
    if (d->nchoice > 0) {
        if (kd & GK_UP) { d->sel = (d->sel + d->nchoice - 1) % d->nchoice; game_sfx(g, SFX_CLICK); }
        if (kd & GK_DOWN) { d->sel = (d->sel + 1) % d->nchoice; game_sfx(g, SFX_CLICK); }
        if (kd & GK_A) {
            if (d->shown < d->text_len) d->shown = d->text_len;
            else { game_sfx(g, SFX_CLICK); dlg_choose(g, d->sel); }
        }
        if (in->touch_down) {
            if (d->shown < d->text_len) { d->shown = d->text_len; return; }
            for (i = 0; i < d->nchoice; i++) {
                int x, y, w, h;
                dlg_button_rect(d->nchoice, i, &x, &y, &w, &h);
                if (hit(in, x, y, w, h)) { game_sfx(g, SFX_CLICK); dlg_choose(g, i); return; }
            }
        }
    } else {
        if (kd & GK_A) dlg_advance(g);
        else if (in->touch_down) {
            if (d->shown < d->text_len) d->shown = d->text_len;
            else dlg_advance(g);
        }
    }
}

void dlg_advance(Game *g)
{
    Dialogue *d = &g->dlg;
    if (!d->active) return;
    if (d->shown < d->text_len) { d->shown = d->text_len; return; }
    if (d->nchoice > 0) { dlg_choose(g, d->sel); return; }
    if (d->script && d->script_idx + 1 < d->script_len) {
        dlg_load_page(g, d->script_idx + 1);
        return;
    }
    {
        int act = d->action, arg = d->arg;
        if (d->script) { act = d->script_end_action; arg = d->script_end_arg; }
        d->active = 0;
        d->script = 0;
        g->bot_mode = BOT_HUD;
        dlg_finish(g, act, arg, 0);
    }
}
void dlg_choose(Game *g, int idx)
{
    Dialogue *d = &g->dlg;
    int act, arg;
    if (!d->active || d->nchoice <= 0) return;
    if (idx < 0) idx = 0;
    if (idx >= d->nchoice) idx = d->nchoice - 1;
    act = d->script ? d->script_end_action : d->action;
    arg = d->script ? d->script_end_arg : d->arg;
    d->active = 0;
    d->script = 0;
    g->bot_mode = BOT_HUD;
    dlg_finish(g, act, arg, idx);
}

/* --------------------------------------------------- interaction logic -- */
static void start_fishing(Game *g);
static void open_panel(Game *g, int mode);
static void mayor_talk(Game *g);
static void museum_talk(Game *g);
static void cafe_talk(Game *g);
static void house_interact(Game *g);
static void resident_talk(Game *g, int cons);
static void tour_offer(Game *g, int kind);
static void give_gift(Game *g, int cons, int slot);
static void read_mail(Game *g, int idx);

static void fly_particles(Game *g)
{
    int k;
    for (k = 0; k < 8; k++) {
        if (g->part_n >= PART_MAX) break;
        g->parts[g->part_n].x = g->px + (int)(prnd(g) % 33u) - 16;
        g->parts[g->part_n].y = g->py;
        g->parts[g->part_n].vx = (int)(prnd(g) % 5u) - 2;
        g->parts[g->part_n].vy = -1;
        g->parts[g->part_n].life = 36 + (int)(prnd(g) % 20u);
        g->parts[g->part_n].col = (k & 1) ? (int)RGB8(255, 224, 120) : (int)RGB8(160, 240, 255);
        g->parts[g->part_n].kind = 1;
        g->part_n++;
    }
}

/* small scripted dialogues used from several places */
static void tip_dialogue(Game *g, int speaker, const char *text)
{
    game_start_dialogue(g, speaker, 0, text, DLG_NONE, 0);
}

static void open_panel(Game *g, int mode)
{
    g->bot_mode = mode;
    g->dlg.active = 0;
    game_sfx(g, SFX_OPEN);
    if (mode == BOT_SHOP) { g->shop_tab = 0; g->shop_sel = 0; }
    else if (mode == BOT_MUSEUM) { g->mus_tab = 0; g->mus_sel = 0; }
    else if (mode == BOT_CLOTHES) { g->cloth_row = 0; g->cloth_sel = (g->hat != 0) ? g->hat : 1; }
    else if (mode == BOT_POST) { g->post_tab = 0; g->post_sel = 0; g->post_stage = 0; }
    else if (mode == BOT_PWP) { g->pwp_sel = 0; }
    else if (mode == BOT_HOUSE) { g->house_sel = 0; g->house_mode = 0; }
    else if (mode == BOT_ISLAND) { g->isl_sel = 0; }
    else if (mode == BOT_BAG) { g->bag_sel = 0; g->bag_mode = 0; }
    else if (mode == BOT_DEX) { g->dex_sel = 0; g->dex_tab = 0; }
    else if (mode == BOT_NOTE) { g->note_page = 0; }
    else if (mode == BOT_ORD) { g->ord_sel = 1; }
}

/* --- resident (generic villager) talk --- */
static void resident_talk(Game *g, int cons)
{
    int first = (g->met_mask & (1u << cons)) == 0;
    const char *line;
    Dialogue *d;
    g->met_mask |= (uint16_t)(1u << cons);
    if (first) line = cons_greet1[cons];
    else line = cons_chat[cons][prnd(g) % 4u];
    {
        const char *sp = thanks_line(g, cons);
        if (sp && !(g->talked_today & (1u << cons))) line = sp;
    }
    game_start_dialogue(g, cons, 1, line, DLG_NPC_MENU, cons);
    d = &g->dlg;
    d->nchoice = 3;
    s_copy(d->choice[0], DLG_CHOICE_CAP, "이야기 더 하기");
    s_copy(d->choice[1], DLG_CHOICE_CAP, "선물 주기");
    s_copy(d->choice[2], DLG_CHOICE_CAP, "그냥 가기");
    d->sel = 0;
}

static void give_gift(Game *g, int cons, int slot)
{
    int item, gain;
    char buf[128];
    if (slot < 0 || slot >= BAG_SLOTS || g->bag_id[slot] == IT_NONE || g->bag_cnt[slot] == 0) {
        game_toast(g, "선물할 아이템이 없어요.");
        return;
    }
    if (g->gift_today & (1u << cons)) {
        game_toast(g, "오늘은 이미 선물을 줬어요. 내일 또 줘요!");
        return;
    }
    item = g->bag_id[slot];
    if (item_kind_of(item) == IK_RELIC) { game_toast(g, "유물은 소중하니 선물할 수 없어요!"); return; }
    bag_take_slot(g, slot);
    gain = (item_kind_of(item) == (int)cons_fav_kind[cons]) ? 2 : 1;
    g->gift_today |= (uint16_t)(1u << cons);
    resident_photo_gain(g, cons, gain);
    str_copy(buf, cons_name[cons]);
    str_cat(buf, gain >= 2 ? "이(가) \"정말 좋아하는 선물!\"이라며 기뻐해요! (하트 +2)" : "이(가) \"고마워요!\" 하며 웃었어요. (하트 +1)");
    game_toast(g, buf);
    game_sfx(g, SFX_CHIME);
    g->bot_mode = BOT_HUD;
    {
        const char *thanks = gain >= 2 ? "우와! 이건 제가 제일 좋아하는 거예요! 정말 고마워요, 촌장님!" : "고마워요, 촌장님! 소중히 간직할게요!";
        game_start_dialogue(g, cons, 1, thanks, DLG_NPC_CHAT, cons);
    }
}

/* --- mayor / town hall --- */
static const ScriptPage kInaugScript[] = {
    { CONS_IEUNG, 1, 0, 0, 0, "촌장님! 드디어 취임식 날이네요. 마을을 대표해서 선서를 받겠습니다!", { 0, 0, 0 } },
    { CONS_IEUNG, 1, 0, 0, 0, "새 촌장님의 취임을 온 마을이 축하합니다! 짝짝짝—!", { 0, 0, 0 } },
    { CONS_IEUNG, 0, 0, 0, 0, "이제부터 이 마을의 주인은 촌장님이에요. 마을 일을 하나씩 함께 해 봐요!", { 0, 0, 0 } }
};
static const ScriptPage kToolsScript[] = {
    { CONS_IEUNG, 1, 0, 0, 0, "촌장님, 마을 살림에 필요한 도구 네 가지를 준비했어요!", { 0, 0, 0 } },
    { CONS_IEUNG, 0, 0, 0, 0, "낚싯대(물가), 잠자리채(곤충), 삽(화석·잡초), 물뿌리개(꽃)예요. L/R 버튼으로 바꿔요!", { 0, 0, 0 } },
    { CONS_IEUNG, 1, 0, 0, 0, "물고기 2마리, 곤충 2마리, 그리고 화석 1개를 감정·기증하면 마을 첫 숙제 완료예요!", { 0, 0, 0 } }
};
static void mayor_talk(Game *g)
{
    if (!(g->flags & F_CS02)) { game_start_cutscene(g, 2); return; }
    if (!(g->flags & F_TENT)) {
        tip_dialogue(g, CONS_IEUNG, "촌장님! 먼저 광장 서쪽, 오솔길 끝의 내 집 부지에 텐트를 쳐 주세요! (A 버튼)");
        return;
    }
    if (!(g->flags & F_INAUG)) {
        game_start_script(g, kInaugScript, 3, DLG_INAUG_DONE, 0);
        return;
    }
    if (!(g->flags & F_TOOLS) && g->chapter >= 2) {
        game_start_script(g, kToolsScript, 3, DLG_TOOLS_DONE, 0);
        return;
    }
    if (g->chapter == 3 && (g->flags & F_GREET3) && (g->flags & F_ERRAND3) && !(g->flags & F_ORD_SET)) {
        game_start_dialogue(g, CONS_IEUNG, 1, "이제 마을의 약속, 조례를 정해 주세요! 어떤 마을을 만들까요?", DLG_NONE, 0);
        g->dlg.action = DLG_MAYOR_MENU;
        g->dlg.nchoice = 2;
        s_copy(g->dlg.choice[0], DLG_CHOICE_CAP, "조례 정하러 가기");
        s_copy(g->dlg.choice[1], DLG_CHOICE_CAP, "조금 있다가");
        return;
    }
    {
        char buf[128];
        game_start_dialogue(g, CONS_IEUNG, 1, "촌장님, 무엇을 도와드릴까요?", DLG_MAYOR_MENU, 0);
        g->dlg.nchoice = 4;
        s_copy(g->dlg.choice[0], DLG_CHOICE_CAP, "마을 조례 바꾸기");
        s_copy(g->dlg.choice[1], DLG_CHOICE_CAP, "마을 현황 보기");
        s_copy(g->dlg.choice[2], DLG_CHOICE_CAP, "공공사업 안내");
        s_copy(g->dlg.choice[3], DLG_CHOICE_CAP, "닫기");
        (void)buf;
    }
}
static void mayor_status(Game *g)
{
    char buf[128];
    str_copy(buf, "칭호: ");
    str_cat(buf, mayor_title(g));
    str_cat(buf, " · ★");
    str_cat_int(buf, stars_of(g));
    str_cat(buf, " (");
    str_cat_int(buf, town_score(g));
    str_cat(buf, ") · 주민 ");
    str_cat_int(buf, resident_count(g) + 1);
    str_cat(buf, "명 · 꽃 ");
    str_cat_int(buf, flowers_bloomed(g));
    str_cat(buf, "송이");
    game_start_dialogue(g, CONS_IEUNG, 1, buf, DLG_NONE, 0);
    /* second page through the script would be complex: add follow-up text inline */
}
static void mayor_pwp_guide(Game *g)
{
    game_start_dialogue(g, CONS_IEUNG, 0,
        "마을 곳곳의 공공사업 부지에 다가가 A 버튼을 누르면 분수대·가로등·벤치·꽃시계·캠핑장을 지을 수 있어요. 강가에는 돌다리, 남쪽 해안에는 420 등대, 동쪽 광장에는 황금 종탑 자리가 있답니다!",
        DLG_NONE, 0);
}

/* --- museum --- */
static void museum_talk(Game *g)
{
    if (g->chapter == 8 && !(g->flags & F_RELIC_SPECIAL) && g->relic_mask == 0x0F) {
        game_start_cutscene(g, 9);
        return;
    }
    if (!(g->flags & F_CS03) && g->ch2_fossil >= 1) {
        game_start_cutscene(g, 3);
        return;
    }
    open_panel(g, BOT_MUSEUM);
}

/* --- cafe --- */
static void cafe_talk(Game *g)
{
    if (g->chapter == 5 && !(g->flags & F_CAFE_DONE)) {
        game_start_dialogue(g, CONS_TIEUT, 1, "촌장님, 커피 알바 한 판 어떠세요? 손님 세 분의 취향을 맞춰 주시면 돼요!", DLG_CAFE_INTRO, 0);
        g->dlg.nchoice = 2;
        s_copy(g->dlg.choice[0], DLG_CHOICE_CAP, "알바 시작!");
        s_copy(g->dlg.choice[1], DLG_CHOICE_CAP, "나중에 할게요");
        return;
    }
    start_cafe_session(g);
}

/* --- player house --- */
static void house_interact(Game *g)
{
    char buf[128];
    if (!(g->flags & F_TENT)) {
        game_start_dialogue(g, -1, 0, "광장 서쪽의 내 집 부지. 여기에 포근한 텐트를 칠까요?", DLG_TENT_OK, 0);
        g->dlg.nchoice = 2;
        s_copy(g->dlg.choice[0], DLG_CHOICE_CAP, "텐트 친다!");
        s_copy(g->dlg.choice[1], DLG_CHOICE_CAP, "취소");
        return;
    }
    str_copy(buf, "내 집 「");
    str_cat(buf, house_name(g->house_level));
    str_cat(buf, "」. 무엇을 할까요?");
    game_start_dialogue(g, -1, 0, buf, DLG_HOUSE_MENU, 0);
    g->dlg.nchoice = 4;
    s_copy(g->dlg.choice[0], DLG_CHOICE_CAP, "잠자기 (다음 날)");
    if (g->house_level < 3) {
        s_copy(g->dlg.choice[1], DLG_CHOICE_CAP, "증축 (");
        s_cat(g->dlg.choice[1], DLG_CHOICE_CAP, house_name(g->house_level + 1));
        s_cat(g->dlg.choice[1], DLG_CHOICE_CAP, " ");
        s_cat_int(g->dlg.choice[1], DLG_CHOICE_CAP, house_upgrade_cost(g->house_level));
        s_cat(g->dlg.choice[1], DLG_CHOICE_CAP, "코인)");
    } else {
        s_copy(g->dlg.choice[1], DLG_CHOICE_CAP, "2층 저택 완성!");
    }
    s_copy(g->dlg.choice[2], DLG_CHOICE_CAP, "가구 배치");
    s_copy(g->dlg.choice[3], DLG_CHOICE_CAP, "닫기");
}

/* --- NPC interaction entry --- */
static void npc_interact(Game *g, int cons)
{
    g->met_mask |= (uint16_t)(1u << cons);
    /* Chapter 3: greet the 3 initial residents */
    if (g->chapter == 3 && (g->greet_mask & INITIAL_RESIDENT_MASK) != INITIAL_RESIDENT_MASK) {
        if ((INITIAL_RESIDENT_MASK & (1u << cons)) && !(g->greet_mask & (1u << cons))) {
            char buf[128];
            g->greet_mask |= (uint16_t)(1u << cons);
            str_copy(buf, cons_name[cons]);
            str_cat(buf, "에게 인사했어요! (");
            str_cat_int(buf, pop16(g->greet_mask & INITIAL_RESIDENT_MASK));
            str_cat(buf, "/3)");
            game_toast(g, buf);
            if ((g->greet_mask & INITIAL_RESIDENT_MASK) == INITIAL_RESIDENT_MASK) {
                g->flags |= F_GREET3;
                game_toast(g, "주민 3명에게 모두 인사했어요! 이제 ㅈ 지읒이의 부탁을 들어주거나, 사무소에서 조례를 정하고, 오두막을 증축해요!");
            }
        }
    }
    switch (cons) {
        case CONS_IEUNG: mayor_talk(g); break;
        case CONS_MIEUM: open_panel(g, BOT_SHOP); break;
        case CONS_SIOT: open_panel(g, BOT_CLOTHES); break;
        case CONS_CHIEUT: open_panel(g, BOT_POST); break;
        case CONS_BIEUP: museum_talk(g); break;
        case CONS_TIEUT: cafe_talk(g); break;
        case CONS_PIEUP:
            if (g->flags & F_ISLAND_OPEN) tip_dialogue(g, cons, "달빛 항해는 언제든 좋아요! 남쪽 선착장 끝으로 오시면 420 열대섬까지 데려다드릴게요.");
            else tip_dialogue(g, cons, "…촌장님, 남쪽 선착장 끝으로 오세요. 달빛이 가장 밝은 밤에, 420 열대섬으로 모셔다드릴게요.");
            break;
        case CONS_SSANG:
            tip_dialogue(g, cons, "종소리는 마음의 것이야! 열다섯 명이 다 모이면 우리 마을은 어떤 바람도 이겨낼 수 있어!");
            break;
        default:
            resident_talk(g, cons);
            break;
    }
}

/* --- doors / structures --- */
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
static void door_interact(Game *g, int sidx)
{
    const StructDef *sd = struct_get(g, g->zone, sidx);
    char buf[128];
    if (!sd) return;
    if (sd->kind == STR_TOWNHALL) { npc_interact(g, CONS_IEUNG); return; }
    if (sd->kind == STR_PLAYERHOUSE) { house_interact(g); return; }
    if (sd->kind == STR_NPCHOUSE) {
        int c = house_resident(g, sd->arg);
        if (c >= 0) {
            str_copy(buf, "「");
            str_cat(buf, cons_name[c]);
            str_cat(buf, "」의 집. ");
            str_cat(buf, cons_role[c]);
            str_cat(buf, "의 아늑한 보금자리예요.");
            tip_dialogue(g, -1, buf);
        } else {
            tip_dialogue(g, -1, "아직 비어 있는 집이에요. 새 이웃이 이사 올 자리랍니다!");
        }
        return;
    }
    if (sd->kind == STR_MART) { open_panel(g, BOT_SHOP); return; }
    if (sd->kind == STR_CLOTHES) { open_panel(g, BOT_CLOTHES); return; }
    if (sd->kind == STR_CAFE) { cafe_talk(g); return; }
    if (sd->kind == STR_POST) { open_panel(g, BOT_POST); return; }
    if (sd->kind == STR_MUSEUM) { museum_talk(g); return; }
    if (sd->kind == STR_BOOTH) { tour_offer(g, sd->arg); return; }
    if (sd->kind == STR_STAND) { open_panel(g, BOT_ISLAND); return; }
}

static void tour_offer(Game *g, int kind)
{
    const char *names[3] = { "제한시간 낚시 투어", "곤충 잡기 투어", "숨은 화석 찾기 투어" };
    char buf[128];
    str_copy(buf, "「");
    str_cat(buf, names[nl_clamp(kind, 0, 2)]);
    str_cat(buf, "」에 도전할까요? 30초 안에 2개를 모으면 메달 1개!");
    game_start_dialogue(g, -1, 0, buf, DLG_TOUR_START, kind);
    g->dlg.nchoice = 2;
    s_copy(g->dlg.choice[0], DLG_CHOICE_CAP, "도전!");
    s_copy(g->dlg.choice[1], DLG_CHOICE_CAP, "나중에");
}

/* ------------------------------------------- dialogue finish handler ---- */
static void errand_offer(Game *g)
{
    game_start_dialogue(g, CONS_JIEUT, 1, "촌장님, 혹시 물고기 한 마리만 나눠 줄 수 있어요? 그럼 오늘 하루 신나게 놀 수 있을 것 같아요!", DLG_ERRAND_OFFER, CONS_JIEUT);
    g->dlg.nchoice = 2;
    s_copy(g->dlg.choice[0], DLG_CHOICE_CAP, "줄게요!");
    s_copy(g->dlg.choice[1], DLG_CHOICE_CAP, "다음에");
}

void dlg_finish(Game *g, int action, int arg, int choice)
{
    char buf[128];
    switch (action) {
        case DLG_NPC_MENU: {
            int cons = arg;
            if (choice == 0) {
                const char *line = cons_chat[cons][prnd(g) % 4u];
                int gain = 0;
                if (!(g->talked_today & (1u << cons))) {
                    g->talked_today |= (uint16_t)(1u << cons);
                    gain = resident_photo_gain(g, cons, g->ordinance == ORD_BEAUTY ? 2 : 1);
                    if (gain > 0) {
                        str_copy(buf, cons_name[cons]);
                        str_cat(buf, "과(와) 이야기했어요. 하트 +");
                        str_cat_int(buf, gain);
                        game_toast(g, buf);
                    }
                }
                game_start_dialogue(g, cons, 1, line, DLG_NPC_CHAT, cons);
            } else if (choice == 1) {
                g->bot_mode = BOT_BAG;
                g->bag_mode = 1;
                g->bag_sel = 0;
                g->gift_cons = cons;
                game_sfx(g, SFX_OPEN);
            }
            break;
        }
        case DLG_NPC_CHAT: {
            int cons = arg;
            if (cons == CONS_JIEUT && g->chapter == 3 && (g->flags & F_GREET3) && !(g->flags & F_ERRAND3)) {
                errand_offer(g);
            } else if (g->chapter >= 8 && g->friendliness[cons] >= 3 && !(g->flags & F_RELIC_TALK)) {
                grant_relic_talk(g);
            }
            break;
        }
        case DLG_ERRAND_OFFER: {
            int cons = arg, i, slot = -1;
            if (choice != 0) break;
            for (i = 0; i < BAG_SLOTS; i++) {
                if (g->bag_id[i] == IT_NONE || g->bag_cnt[i] == 0) continue;
                if (item_kind_of(g->bag_id[i]) == IK_FISH) { slot = i; break; }
            }
            if (slot < 0) {
                game_start_dialogue(g, cons, 3, "앗, 물고기가 없나요? 낚싯대로 잡아서 다시 와 주세요!", DLG_NONE, 0);
                break;
            }
            bag_take_slot(g, slot);
            g->flags |= F_ERRAND3;
            resident_photo_gain(g, cons, 1);
            game_start_dialogue(g, cons, 1, "와아, 진짜 물고기다! 고마워요 촌장님! 약속대로 심부름 완료!", DLG_NONE, 0);
            game_toast(g, "심부름 완료! ㅈ 지읒이가 신나서 폴짝폴짝 뛰어요.");
            game_sfx(g, SFX_CHIME);
            break;
        }
        case DLG_HOUSE_MENU: {
            if (choice == 0) {
                game_start_dialogue(g, -1, 0, "푹 자고 내일 아침을 맞이할까요? (꽃이 자라고 편지가 도착해요)", DLG_SLEEP_OK, 0);
                g->dlg.nchoice = 2;
                s_copy(g->dlg.choice[0], DLG_CHOICE_CAP, "잘 자요!");
                s_copy(g->dlg.choice[1], DLG_CHOICE_CAP, "아직 할 일이 있어요");
            } else if (choice == 1) {
                if (g->house_level >= 3) { game_toast(g, "이미 2층 저택이에요! 멋져요!"); break; }
                str_copy(buf, "「");
                str_cat(buf, house_name(g->house_level + 1));
                str_cat(buf, "」 증축 비용은 ");
                str_cat_int(buf, house_upgrade_cost(g->house_level));
                str_cat(buf, "코인이에요. 증축할까요?");
                game_start_dialogue(g, -1, 0, buf, DLG_UPGRADE_OK, 0);
                g->dlg.nchoice = 2;
                s_copy(g->dlg.choice[0], DLG_CHOICE_CAP, "증축한다!");
                s_copy(g->dlg.choice[1], DLG_CHOICE_CAP, "취소");
            } else if (choice == 2) {
                g->bot_mode = BOT_HOUSE;
                g->house_sel = 0;
                g->house_mode = 0;
                game_sfx(g, SFX_OPEN);
            }
            break;
        }
        case DLG_SLEEP_OK:
            if (choice == 0) do_sleep(g);
            break;
        case DLG_UPGRADE_OK:
            if (choice == 0) upgrade_house(g);
            break;
        case DLG_MAYOR_MENU:
            if (choice == 0) { g->bot_mode = BOT_ORD; g->ord_sel = (g->ordinance ? g->ordinance : 1); game_sfx(g, SFX_OPEN); }
            else if (choice == 1) mayor_status(g);
            else if (choice == 2) mayor_pwp_guide(g);
            break;
        case DLG_CAFE_INTRO:
            if (choice == 0) start_cafe_session(g);
            break;
        case DLG_TOUR_START:
            if (choice == 0) start_tour(g, arg);
            break;
        case DLG_CAMP_INVITE: {
            int cons = arg;
            if (choice == 0) {
                g->recruit_mask |= (uint16_t)(1u << cons);
                g->flags |= F_CAMP_INVITED;
                g->camp_visitor = -1;
                game_sfx(g, SFX_CHAPTER);
                sync_residents(g);
            }
            break;
        }
        case DLG_MEDAL_RELIC:
            if (choice == 0) {
                if (arg == IT_RELIC2) {
                    if (g->chapter >= 8 && !(g->relic_mask & 4u) && g->medals >= 2) {
                        grant_relic_exchange(g, 2);
                    } else game_toast(g, "메달이 부족하거나 아직 필요하지 않아요.");
                } else if (arg == IT_COCONUT) {
                    if (g->medals >= 1) { g->medals--; bag_add(g, IT_COCONUT, 1); game_toast(g, "야자열매를 받았어요!"); game_sfx(g, SFX_BUY); }
                    else game_toast(g, "메달이 부족해요!");
                } else if (arg == IT_FURN10) {
                    if (g->medals >= 4) { g->medals = (uint16_t)(g->medals - 4); bag_add(g, IT_FURN10, 1); game_toast(g, "해먹을 받았어요!"); game_sfx(g, SFX_BUY); }
                    else game_toast(g, "메달이 부족해요!");
                }
            }
            break;
        case DLG_TENT_OK:
            if (choice == 0) {
                g->flags |= F_TENT;
                g->house_level = 0;
                game_toast(g, "텐트를 쳤어요! 이제 사무소의 ㅇ 이응이에게 가서 취임식을 해요!");
                game_sfx(g, SFX_CHAPTER);
                fly_particles(g);
            }
            break;
        case DLG_INAUG_DONE:
            if (!(g->flags & F_INAUG)) {
                g->flags |= F_INAUG;
                g->chapter = 2;
                game_banner(g, chapter_titles[1]);
                game_toast(g, "촌장 취임 완료! 사무소의 ㅇ 이응이에게 도구를 받으세요.");
                game_sfx(g, SFX_CHAPTER);
                fly_particles(g);
            }
            break;
        case DLG_TOOLS_DONE:
            if (!(g->flags & F_TOOLS)) give_tools(g);
            break;
        default:
            break;
    }
}

/* ====================================================================== */
/*  action detection                                                       */
/* ====================================================================== */
static void facing_tile(const Game *g, int *tx, int *ty)
{
    int ox = g->px >> 4, oy = g->py >> 4;
    *tx = ox; *ty = oy;
    if (g->pdir == 0) (*ty)++;
    else if (g->pdir == 1) (*ty)--;
    else if (g->pdir == 2) (*tx)--;
    else (*tx)++;
}
static int dist2(int ax, int ay, int bx, int by)
{
    int dx = ax - bx, dy = ay - by;
    return dx * dx + dy * dy;
}
static int plot_center(const Game *g, int plot, int *cx, int *cy)
{
    int tx, ty, k;
    pwp_plot_info(plot, &tx, &ty, &k);
    if (plot == 6) {
        /* bridge: closer of the two river tiles */
        int ax = 17 * 16 + 8, bx = 18 * 16 + 8, cyy = 14 * 16 + 10;
        int da = dist2(g->px, g->py, ax, cyy), db = dist2(g->px, g->py, bx, cyy);
        if (cx) *cx = (da <= db) ? ax : bx;
        if (cy) *cy = cyy;
        return 1;
    }
    if (cx) *cx = tx * 16 + 8;
    if (cy) *cy = ty * 16 + 10;
    return 1;
}
static int find_digspot(const Game *g, int tx, int ty)
{
    int i;
    for (i = 0; i < g->dig_n; i++)
        if (g->digspots[i].on && g->digspots[i].tx == tx && g->digspots[i].ty == ty) return i;
    return -1;
}
static int find_weed(const Game *g, int tx, int ty)
{
    int i;
    for (i = 0; i < g->weed_n; i++)
        if (g->weeds[i].on && g->weeds[i].tx == tx && g->weeds[i].ty == ty) return i;
    return -1;
}

int game_get_action(const Game *g, int *arg_out)
{
    int i, fx, fy, ox, oy, z = g->zone, best = -1, bestd = 0;
    int door_fb = -1, door_fbd = 0;
    if (arg_out) *arg_out = 0;
    ox = g->px >> 4; oy = g->py >> 4;
    facing_tile(g, &fx, &fy);

    /* 1. NPCs in this zone */
    for (i = 0; i < CONS_TOTAL; i++) {
        int wx, wy, d;
        if (!npc_active(g, i)) continue;
        if (npc_zone(g, i) != z) continue;
        if (i == CONS_BIEUP && z == ZONE_VILLAGE && (g->flags & F_MAIN_OPEN)) continue;
        npc_world_pos(g, i, &wx, &wy);
        d = dist2(g->px, g->py, wx, wy);
        if (d <= 20 * 20 && (best < 0 || d < bestd)) { best = i; bestd = d; }
    }
    if (best >= 0) { if (arg_out) *arg_out = best; return ACT_NPC; }

    /* 2. doors: standing right on a door tile wins immediately, otherwise
     *    remember the nearest door as a fallback after facing tile checks */
    for (i = 0; i < struct_count_zone(z); i++) {
        const StructDef *sd = struct_get(g, z, i);
        int wx, wy, d;
        if (!sd) continue;
        door_world_pos(g, sd->door_tx, sd->door_ty, &wx, &wy);
        if (sd->kind == STR_BOOTH || sd->kind == STR_STAND) { wx = sd->tx * 16 + 8; wy = sd->ty * 16 + 12; }
        d = dist2(g->px, g->py, wx, wy);
        if (d <= 12 * 12) {
            if (sd->kind == STR_BOOTH) { if (arg_out) *arg_out = sd->arg; return ACT_TOUR; }
            if (sd->kind == STR_STAND) { return ACT_MEDAL; }
            if (arg_out) *arg_out = i;
            return ACT_DOOR;
        }
        if (d <= 20 * 20 && (door_fb < 0 || d < door_fbd)) { door_fb = i; door_fbd = d; }
    }

    /* 3. facing-tile specials (dig / weed / soil / flower / fruit tree) */
    {
        int txs[2], tys[2], k;
        txs[0] = fx; tys[0] = fy; txs[1] = ox; tys[1] = oy;
        for (k = 0; k < 2; k++) {
            int tx = txs[k], ty = tys[k], idx;
            if ((idx = find_digspot(g, tx, ty)) >= 0 && (z == ZONE_VILLAGE || z == ZONE_ISLAND)) { if (arg_out) *arg_out = idx; return ACT_DIG; }
        }
        for (k = 0; k < 2; k++) {
            int tx = txs[k], ty = tys[k], idx;
            if ((idx = find_weed(g, tx, ty)) >= 0 && z == ZONE_VILLAGE) { if (arg_out) *arg_out = idx; return ACT_WEED; }
        }
        if (z == ZONE_VILLAGE) {
            int bed = soil_bed_index(g, fx, fy);
            if (bed >= 0 && g->fl_state[bed] == 0) { if (arg_out) *arg_out = bed; return ACT_SOIL; }
            if (bed >= 0 && g->fl_state[bed] > 0) { if (arg_out) *arg_out = bed; return ACT_FLOWER; }
            for (i = 0; i < FRUIT_TREE_COUNT; i++) {
                int tx, ty;
                fruit_tree_tile(i, &tx, &ty, 0);
                if (tx == fx && ty == fy) { if (arg_out) *arg_out = i; return ACT_TREE; }
            }
        }
    }

    /* 4. nearby door fallback */
    if (door_fb >= 0) {
        const StructDef *sd = struct_get(g, z, door_fb);
        if (sd) {
            if (sd->kind == STR_BOOTH) { if (arg_out) *arg_out = sd->arg; return ACT_TOUR; }
            if (sd->kind == STR_STAND) { return ACT_MEDAL; }
            if (arg_out) *arg_out = door_fb;
            return ACT_DOOR;
        }
    }

    /* 5. PWP plots & campsite visitor (village) */
    if (z == ZONE_VILLAGE) {
        for (i = 0; i < PWP_SITE_COUNT; i++) {
            int cx, cy, d;
            plot_center(g, i, &cx, &cy);
            d = dist2(g->px, g->py, cx, cy);
            if (d <= 20 * 20) { if (arg_out) *arg_out = i; return ACT_PLOT; }
        }
        if (g->camp_visitor >= 0 && pwp_is_built(g, PWP_CAMP)) {
            for (i = 0; i < PWP_FREE_PLOTS; i++) {
                if (g->plot_pwp[i] == PWP_CAMP) {
                    int cx, cy;
                    plot_center(g, i, &cx, &cy);
                    if (dist2(g->px, g->py, cx, cy) <= 20 * 20) { if (arg_out) *arg_out = g->camp_visitor; return ACT_CAMP; }
                }
            }
        }
    }

    /* 6. water (fishing) */
    if ((char)map_char(g, z, fx, fy) == '~') return ACT_WATER;

    /* 7. bugs */
    best = -1; bestd = 0;
    for (i = 0; i < g->bug_n; i++) {
        int d;
        if (!g->bugs[i].alive) continue;
        d = dist2(g->px, g->py, g->bugs[i].x, g->bugs[i].y);
        if (d <= 22 * 22 && (best < 0 || d < bestd)) { best = i; bestd = d; }
    }
    if (best >= 0) { if (arg_out) *arg_out = best; return ACT_BUG; }

    return ACT_NONE;
}

/* ====================================================================== */
/*  doing actions                                                          */
/* ====================================================================== */
static void start_fishing(Game *g)
{
    if (!(g->flags & F_TOOLS)) { game_toast(g, "아직 낚싯대가 없어요. 사무소의 ㅇ 이응이에게 받으세요."); return; }
    g->bot_mode = BOT_FISH;
    g->fish_phase = 0;
    g->fish_wait = 40 + (int)(prnd(g) % 110u);
    g->fish_timer = 0;
    g->fish_bar = 0;
    g->fish_anim = 0;
    g->fish_result = 0;
    g->fish_from_island = (g->zone == ZONE_ISLAND);
    game_sfx(g, SFX_CAST);
}

static void do_fishing_update(Game *g, const GameInput *in)
{
    int kd = in->keys_down;
    int act = (kd & GK_A) || in->touch_down;
    char buf[128];
    switch (g->fish_phase) {
        case 0:
            if (kd & GK_B) { g->bot_mode = BOT_HUD; return; }
            g->fish_wait--;
            if (g->fish_wait <= 0) {
                g->fish_phase = 1;
                g->fish_timer = 42;
                game_sfx(g, SFX_BITE);
            }
            break;
        case 1:
            g->fish_timer--;
            if (act) {
                g->fish_phase = 2;
                g->fish_zone = 20 + (int)(prnd(g) % 60u);
                g->fish_zone_w = 12;
                g->fish_bar = 0;
                g->fish_dir = 1;
                game_sfx(g, SFX_CLICK);
            } else if (g->fish_timer <= 0) {
                game_toast(g, "앗, 물고기가 도망쳤어요!");
                game_sfx(g, SFX_ERROR);
                g->bot_mode = BOT_HUD;
            }
            break;
        case 2: {
            int diff;
            g->fish_bar += g->fish_dir * 5;
            if (g->fish_bar >= 100) { g->fish_bar = 100; g->fish_dir = -1; }
            if (g->fish_bar <= 0) { g->fish_bar = 0; g->fish_dir = 1; }
            if (act) {
                diff = g->fish_bar - g->fish_zone;
                if (diff < 0) diff = -diff;
                if (diff <= g->fish_zone_w) {
                    int item = catch_fish_result(g);
                    if (bag_add(g, item, 1)) {
                        dex_add(g, item);
                        str_copy(buf, "「");
                        str_cat(buf, item_name_str(item));
                        str_cat(buf, "」을(를) 잡았어요!");
                        game_toast(g, buf);
                        game_sfx(g, SFX_CATCH);
                        if (g->zone == ZONE_ISLAND) g->flags |= F_ISLAND_FISH;
                        if (!(g->flags & F_CS03)) g->ch2_fish++;
                        if (g->chapter >= 8) { g->relic_fish_cnt++; check_relics(g); }
                        if (g->tour_kind == 0) {
                            g->tour_catches++;
                            if (g->tour_catches >= 2) finish_tour(g, 0);
                        }
                    } else {
                        game_toast(g, "주머니가 가득 찼어요!");
                        game_sfx(g, SFX_ERROR);
                    }
                } else {
                    game_toast(g, "아쉽다, 놓쳤어요!");
                    game_sfx(g, SFX_ERROR);
                }
                g->bot_mode = BOT_HUD;
            }
            break;
        }
        default:
            g->bot_mode = BOT_HUD;
            break;
    }
}

static void do_catch_bug(Game *g, int idx)
{
    char buf[128];
    int item;
    if (idx < 0 || idx >= g->bug_n || !g->bugs[idx].alive) return;
    if (!(g->flags & F_TOOLS)) { game_toast(g, "잠자리채가 필요해요!"); return; }
    item = IT_BUG0 + g->bugs[idx].sp;
    if (!bag_add(g, item, 1)) { game_toast(g, "주머니가 가득 찼어요!"); return; }
    g->bugs[idx].alive = 0;
    dex_add(g, item);
    str_copy(buf, "「");
    str_cat(buf, item_name_str(item));
    str_cat(buf, "」을(를) 잡았어요!");
    game_toast(g, buf);
    game_sfx(g, SFX_CATCH);
    if (!(g->flags & F_CS03)) g->ch2_bug++;
    if (g->tour_kind == 1) {
        g->tour_catches++;
        if (g->tour_catches >= 2) finish_tour(g, 1);
    }
}

static void do_dig(Game *g, int spot)
{
    int found = -1;
    if (!(g->flags & F_TOOLS)) { game_toast(g, "삽이 필요해요!"); return; }
    if (g->tool != TOOL_SHOVEL) { game_toast(g, "삽을 골라 주세요! (L/R 버튼으로 도구 교체)"); return; }
    if (spot < 0 || spot >= g->dig_n || !g->digspots[spot].on) return;
    if (!bag_add(g, IT_FOSSIL_RAW, 1)) { game_toast(g, "주머니가 가득 찼어요!"); return; }
    g->digspots[spot].on = 0;
    found = 1;
    game_toast(g, "미감정 화석을 캤어요! 박물관의 ㅂ 비읍이에게 감정받으세요.");
    game_sfx(g, SFX_GATHER);
    if (g->chapter >= 8) { g->relic_dig_cnt++; check_relics(g); }
    if (g->tour_kind == 2) {
        g->tour_catches++;
        if (g->tour_catches >= 2) finish_tour(g, 2);
    }
    (void)found;
}

static void do_soil(Game *g, int bed)
{
    if (bed < 0 || bed >= BED_MAX) return;
    if (g->fl_state[bed] == 0) {
        if (bag_count(g, IT_SEED) <= 0) { game_toast(g, "꽃씨가 없어요! 피클 마트에서 살 수 있어요."); return; }
        bag_remove(g, IT_SEED, 1);
        g->fl_state[bed] = 1;
        g->fl_water[bed] = 0;
        g->fl_color[bed] = (uint8_t)(prnd(g) % 4u);
        game_toast(g, "꽃씨를 심었어요! 물뿌리개로 물을 주면 쑥쑥 자라요.");
        game_sfx(g, SFX_PLANT);
    }
}
static void do_flower(Game *g, int bed)
{
    if (bed < 0 || bed >= BED_MAX) return;
    if (g->fl_state[bed] == 0) return;
    if (g->fl_state[bed] < 3) {
        if (!(g->flags & F_TOOLS)) { game_toast(g, "물뿌리개가 필요해요!"); return; }
        if (g->tool != TOOL_CAN) { game_toast(g, "물뿌리개를 골라 주세요! (L/R 버튼)"); return; }
        if (g->fl_water[bed]) { game_toast(g, "이미 물을 줬어요! 자는 동안 자라요."); return; }
        g->fl_water[bed] = 1;
        game_toast(g, "물을 줬어요! 내일 아침에 한 뼘 더 자라요.");
        game_sfx(g, SFX_SPLASH);
    } else {
        if (bag_add(g, IT_FLOWER, 1)) {
            g->fl_state[bed] = 0;
            g->fl_water[bed] = 0;
            game_toast(g, "활짝 핀 꽃을 땄어요!");
            game_sfx(g, SFX_GATHER);
        } else game_toast(g, "주머니가 가득 찼어요!");
    }
}

int game_action(Game *g)
{
    int arg = 0, kind = game_get_action(g, &arg);
    char buf[128];
    switch (kind) {
        case ACT_NPC:
            npc_interact(g, arg);
            return 1;
        case ACT_DOOR:
            door_interact(g, arg);
            return 1;
        case ACT_PLOT:
            g->pwp_plot = arg;
            g->pwp_sel = 0;
            g->bot_mode = BOT_PWP;
            game_sfx(g, SFX_OPEN);
            return 1;
        case ACT_TOUR:
            tour_offer(g, arg);
            return 1;
        case ACT_MEDAL:
            open_panel(g, BOT_ISLAND);
            return 1;
        case ACT_CAMP: {
            int c = arg;
            str_copy(buf, cons_name[c]);
            str_cat(buf, "이(가) 캠핑장에 놀러 왔어요! 우리 마을에 살지 않을래요?");
            game_start_dialogue(g, c, 1, buf, DLG_CAMP_INVITE, c);
            g->dlg.nchoice = 2;
            s_copy(g->dlg.choice[0], DLG_CHOICE_CAP, "우리 마을로 초대!");
            s_copy(g->dlg.choice[1], DLG_CHOICE_CAP, "다음에");
            return 1;
        }
        case ACT_FISH:
        case ACT_WATER:
            start_fishing(g);
            return 1;
        case ACT_DIG:
            do_dig(g, arg);
            return 1;
        case ACT_BUG:
            do_catch_bug(g, arg);
            return 1;
        case ACT_WEED:
            if (arg >= 0 && arg < g->weed_n && g->weeds[arg].on) {
                g->weeds[arg].on = 0;
                game_toast(g, "잡초를 뽑았어요! 마을이 깔끔해졌어요.");
                game_sfx(g, SFX_GATHER);
            }
            return 1;
        case ACT_SOIL:
            do_soil(g, arg);
            return 1;
        case ACT_FLOWER:
            do_flower(g, arg);
            return 1;
        case ACT_TREE: {
            int tx, ty, item;
            if (arg < 0 || arg >= FRUIT_TREE_COUNT) return 0;
            fruit_tree_tile(arg, &tx, &ty, &item);
            if (g->fruit_day[arg] == (uint8_t)(g->day & 0xFF)) { game_toast(g, "열매가 아직 열리지 않았어요. 내일 다시 와요!"); return 1; }
            if (!bag_add(g, item, 1)) { game_toast(g, "주머니가 가득 찼어요!"); return 1; }
            g->fruit_day[arg] = (uint8_t)(g->day & 0xFF);
            str_copy(buf, "나무를 흔들어 「");
            str_cat(buf, item_name_str(item));
            str_cat(buf, "」을(를) 땄어요!");
            game_toast(g, buf);
            game_sfx(g, SFX_GATHER);
            return 1;
        }
        default:
            return 0;
    }
}

/* ====================================================================== */
/*  chapters                                                               */
/* ====================================================================== */
const char *chapter_title(int ch) { return chapter_titles[nl_clamp(ch, 1, CHAPTER_MAX) - 1]; }

int chapter_goal(const Game *g, char *buf, int cap, int *done, int *need)
{
    char t[128];
    int d = 0, n = 1;
    t[0] = 0;
    if (g->chapter == 1) {
        if (!(g->flags & F_CS02)) { str_copy(t, "사무소 광장의 ㅇ 이응이를 만나자"); d = 0; n = 1; }
        else if (!(g->flags & F_TENT)) { str_copy(t, "내 집 부지(광장 서쪽)에 텐트 치기"); d = 0; n = 1; }
        else if (!(g->flags & F_INAUG)) { str_copy(t, "사무소로 가서 촌장 취임식 하기"); d = 0; n = 1; }
        else { str_copy(t, "촌장 취임 완료!"); d = 1; n = 1; }
    } else if (g->chapter == 2) {
        if (!(g->flags & F_TOOLS)) { str_copy(t, "ㅇ 이응이에게 도구 4종 받기"); d = 0; n = 1; }
        else {
            int f = g->ch2_fish > 2 ? 2 : g->ch2_fish;
            int b = g->ch2_bug > 2 ? 2 : g->ch2_bug;
            int fo = g->ch2_fossil > 1 ? 1 : g->ch2_fossil;
            str_copy(t, "물고기 ");
            str_cat_int(t, f); str_cat(t, "/2 · 곤충 ");
            str_cat_int(t, b); str_cat(t, "/2 · 화석 기증 ");
            str_cat_int(t, fo); str_cat(t, "/1");
            d = f + b + fo; n = 5;
        }
    } else if (g->chapter == 3) {
        int gr = pop16(g->greet_mask & INITIAL_RESIDENT_MASK);
        if (!(g->flags & F_GREET3)) {
            str_copy(t, "초기 주민 3명에게 인사 (");
            str_cat_int(t, gr); str_cat(t, "/3)");
            d = gr; n = 3;
        } else if (!(g->flags & F_ERRAND3)) {
            str_copy(t, "ㅈ 지읒이의 심부름: 물고기 1마리 선물");
            d = 0; n = 1;
        } else if (!(g->flags & F_ORD_SET)) {
            str_copy(t, "사무소에서 마을 조례 정하기");
            d = 0; n = 1;
        } else if (g->house_level < 1) {
            str_copy(t, "내 집을 오두막으로 증축 (300코인)");
            d = 0; n = 1;
        } else { str_copy(t, "조례 선포식 준비 완료!"); d = 1; n = 1; }
    } else if (g->chapter == 4) {
        if (!(g->flags & F_CROSS_SEEN)) { str_copy(t, "북쪽 철도 건널목으로 가자"); d = 0; n = 1; }
        else {
            int a = (g->flags & F_SHOP_BOUGHT) ? 1 : 0;
            int b = (g->flags & F_CLOTHES_CHG) ? 1 : 0;
            int c = (g->flags & F_PWP_FIRST) ? 1 : 0;
            str_copy(t, "마트 장보기 ");
            str_cat(t, a ? "O" : "X"); str_cat(t, " · 옷가게 변신 ");
            str_cat(t, b ? "O" : "X"); str_cat(t, " · 첫 공공사업 ");
            str_cat(t, c ? "O" : "X");
            d = a + b + c; n = 3;
        }
    } else if (g->chapter == 5) {
        int s = g->cafe_served > 3 ? 3 : g->cafe_served;
        str_copy(t, "트래버 카페 알바 서빙 (");
        str_cat_int(t, s); str_cat(t, "/3)");
        d = s; n = 3;
    } else if (g->chapter == 6) {
        int a = pwp_is_built(g, PWP_STONEBRIDGE) ? 1 : 0;
        int b = pwp_is_built(g, PWP_CAMP) ? 1 : 0;
        int c = g->mart_tier >= 2 ? 1 : 0;
        int fl = flowers_bloomed(g); if (fl > 8) fl = 8;
        int st = stars_of(g); int sd = st >= 3 ? 1 : 0;
        str_copy(t, "돌다리 ");
        str_cat(t, a ? "O" : "X"); str_cat(t, " · 꽃 ");
        str_cat_int(t, fl); str_cat(t, "/8 · 캠핑장 ");
        str_cat(t, b ? "O" : "X"); str_cat(t, " · 슈퍼 ");
        str_cat(t, c ? "O" : "X"); str_cat(t, " · ★");
        str_cat_int(t, st);
        d = a + b + c + sd + fl; n = 12;
    } else if (g->chapter == 7) {
        if (!(g->flags & F_ISLAND_OPEN)) { str_copy(t, "남쪽 선착장 끝으로 가서 ㅍ 피읖이를 만나자"); d = 0; n = 1; }
        else {
            int tr = 0;
            if (g->flags & F_TOUR_FISH) tr++;
            if (g->flags & F_TOUR_BUG) tr++;
            if (g->flags & F_TOUR_FOSSIL) tr++;
            if (tr > 2) tr = 2;
            int rf = (g->flags & F_ISLAND_FISH) ? 1 : 0;
            str_copy(t, "섬 투어 2종 (");
            str_cat_int(t, tr); str_cat(t, "/2) · 희귀 물고기 ");
            str_cat(t, rf ? "O" : "X");
            d = tr + rf; n = 3;
        }
    } else if (g->chapter == 8) {
        int r = pop16(g->relic_mask & 0x0F);
        str_copy(t, "조합 유물 4조각 (");
        str_cat_int(t, r); str_cat(t, "/4)");
        str_cat(t, " — 낚시 3 · 삽질 2 · 메달 · 하트 3");
        d = r; n = 4;
    } else if (g->chapter == 9) {
        int a = pwp_is_built(g, PWP_LIGHTHOUSE) ? 1 : 0;
        int b = pwp_is_built(g, PWP_BELL) ? 1 : 0;
        int c = g->house_level >= 3 ? 1 : 0;
        int e = g->mart_tier >= 3 ? 1 : 0;
        int st = stars_of(g); int sd = st >= 5 ? 1 : 0;
        str_copy(t, "등대 ");
        str_cat(t, a ? "O" : "X"); str_cat(t, " · 종탑 ");
        str_cat(t, b ? "O" : "X"); str_cat(t, " · 2층 저택 ");
        str_cat(t, c ? "O" : "X"); str_cat(t, " · 백화점 ");
        str_cat(t, e ? "O" : "X"); str_cat(t, " · ★");
        str_cat_int(t, st);
        d = a + b + c + e + sd; n = 5;
    } else if (g->chapter == 10) {
        str_copy(t, "동쪽 광장의 황금 종탑으로 가서 대축제를 열자!");
        d = 0; n = 1;
    } else {
        str_copy(t, "자유 놀이! 도감 36종 완성과 마을 꾸미기를 즐겨요");
        d = 1; n = 1;
    }
    if (buf && cap > 0) s_copy(buf, cap, t);
    if (done) *done = d;
    if (need) *need = n;
    return d >= n;
}

void game_cutscene_finish(Game *g, int id)
{
    char buf[128];
    switch (id) {
        case 1:
            g->zone = ZONE_VILLAGE;
            zone_spawn(ZONE_VILLAGE, &g->px, &g->py);
            g->pdir = 0;
            g->cam_x_q8 = g->px << 8;
            g->day_time = 300;
            game_banner(g, chapter_titles[0]);
            game_toast(g, "북쪽 철길 아래, 광장의 ㅇ 이응이를 찾아가 보세요!");
            break;
        case 2:
            g->flags |= F_CS02;
            game_toast(g, "광장 서쪽 오솔길 끝, 내 집 부지로 가서 텐트를 치세요! (A)");
            break;
        case 3:
            g->flags |= F_CS03;
            g->chapter = 3;
            game_banner(g, chapter_titles[2]);
            game_toast(g, "초기 주민 3명(니은이·비읍이·지읒이)에게 인사해요!");
            break;
        case 4:
            g->flags |= F_CS04;
            g->chapter = 4;
            game_banner(g, chapter_titles[3]);
            game_toast(g, "북쪽 철도 건널목의 신호등을 보러 가요!");
            break;
        case 5:
            g->flags |= F_CROSS_SEEN | F_MAIN_OPEN;
            g->zone = ZONE_VILLAGE;
            g->px = 13 * 16 + 8; g->py = 1 * 16 + 12;
            g->cam_x_q8 = g->px << 8;
            game_toast(g, "상점가 개방! 이제 철길을 건너 마트·옷가게·카페·우체국·박물관에 갈 수 있어요.");
            break;
        case 6:
            g->flags |= F_CAFE_DONE;
            g->chapter = 6;
            game_banner(g, chapter_titles[5]);
            game_toast(g, "★3 마을 목표: 돌다리 · 꽃 8송이 · 캠핑장 · 마트 슈퍼 확장!");
            break;
        case 7:
            g->flags |= F_CS07;
            g->chapter = 7;
            game_banner(g, chapter_titles[6]);
            game_toast(g, "남쪽 선착장 끝으로! 달빛이 밝은 밤, 420 열대섬으로 출발해요.");
            break;
        case 8:
            g->flags |= F_ISLAND_OPEN;
            g->zone = ZONE_ISLAND;
            zone_spawn(ZONE_ISLAND, &g->px, &g->py);
            g->pdir = 1;
            g->cam_x_q8 = g->px << 8;
            spawn_bugs(g);
            game_toast(g, "420 열대섬 도착! 부스에서 미니게임 투어를 하고, 밤바다에서 희귀 물고기를 낚아요.");
            break;
        case 9:
            g->flags |= F_RELIC_SPECIAL;
            g->chapter = 9;
            game_banner(g, chapter_titles[8]);
            sync_residents(g);
            g->save_dirty = 1; g->save_request = 1;
            game_start_cutscene(g, 10);
            return;
        case 10:
            g->flags |= F_SSANG;
            sync_residents(g);
            game_toast(g, "ㅃ 빠밤이가 각성했어요! 420 등대 · 황금 종탑 · 2층 저택 · 백화점을 준비해요!");
            game_sfx(g, SFX_GOLD);
            break;
        case 11:
            g->flags |= F_BELL_DONE;
            g->chapter = 10;
            game_banner(g, chapter_titles[9]);
            game_toast(g, "동쪽 광장의 황금 종탑으로 가서 피클의 숲 대축제를 열어요!");
            break;
        case 12:
            g->flags |= F_ENDING;
            g->chapter = CHAPTER_FREE;
            g->bot_mode = BOT_CREDITS;
            g->credits_timer = 0;
            g->save_dirty = 1; g->save_request = 1;
            sync_residents(g);
            return;
        default:
            break;
    }
    g->state = ST_PLAY;
    g->bot_mode = BOT_HUD;
    sync_residents(g);
    /* show queued move-in announcement promptly */
    if (g->movein_n > 0 && g->movein_show_frames <= 0) {
        g->movein_show_cons = g->movein_q[0];
        g->movein_show_frames = 210;
        { int i; for (i = 1; i < g->movein_n; i++) g->movein_q[i - 1] = g->movein_q[i]; g->movein_n--; }
    }
    g->save_dirty = 1;
    g->save_request = 1;
    (void)buf;
}

void check_progress(Game *g)
{
    if (g->state != ST_PLAY || g->cs.active || g->dlg.active) return;
    if (g->bot_mode == BOT_CREDITS || g->bot_mode == BOT_PICKER) return;
    switch (g->chapter) {
        case 1:
            if (g->flags & F_INAUG) {
                g->chapter = 2;
                game_banner(g, chapter_titles[1]);
                g->save_dirty = 1;
            }
            break;
        case 2:
            if (!(g->flags & F_CS03) && g->ch2_fish >= 2 && g->ch2_bug >= 2 && g->ch2_fossil >= 1) {
                game_start_cutscene(g, 3);
            }
            break;
        case 3:
            if (!(g->flags & F_CS04) && (g->flags & F_GREET3) && (g->flags & F_ERRAND3) &&
                (g->flags & F_ORD_SET) && g->house_level >= 1) {
                game_start_cutscene(g, 4);
            }
            break;
        case 4: {
            int near_rail = (g->zone == ZONE_VILLAGE && (g->py >> 4) <= 2 && ((g->px >> 4) == 13 || (g->px >> 4) == 14));
            if (!(g->flags & F_CROSS_SEEN) && g->chapter >= 4 && near_rail) {
                game_start_cutscene(g, 5);
                break;
            }
            if ((g->flags & F_SHOP_BOUGHT) && (g->flags & F_CLOTHES_CHG) && (g->flags & F_PWP_FIRST)) {
                g->chapter = 5;
                game_banner(g, chapter_titles[4]);
                game_toast(g, "상점가의 트래버 카페로 가서 알바를 해 보세요!");
                sync_residents(g);
                g->save_dirty = 1;
            }
            break;
        }
        case 6: {
            if (!(g->flags & F_CS07) && pwp_is_built(g, PWP_STONEBRIDGE) && pwp_is_built(g, PWP_CAMP) &&
                flowers_bloomed(g) >= 8 && g->mart_tier >= 2 && stars_of(g) >= 3) {
                game_start_cutscene(g, 7);
            }
            break;
        }
        case 7: {
            int tr = 0;
            if (g->flags & F_TOUR_FISH) tr++;
            if (g->flags & F_TOUR_BUG) tr++;
            if (g->flags & F_TOUR_FOSSIL) tr++;
            if ((g->flags & F_ISLAND_OPEN) && tr >= 2 && (g->flags & F_ISLAND_FISH)) {
                g->chapter = 8;
                game_banner(g, chapter_titles[7]);
                game_toast(g, "조합 유물 4조각을 모아 박물관의 ㅂ 비읍이에게 가져가요!");
                g->save_dirty = 1;
            }
            break;
        }
        case 9: {
            if (!(g->flags & F_SSANG)) break;
            if ((g->flags & F_BELL_DONE)) break;
            if (pwp_is_built(g, PWP_LIGHTHOUSE) && pwp_is_built(g, PWP_BELL) && g->house_level >= 3 &&
                g->mart_tier >= 3 && stars_of(g) >= 5) {
                int d = dist2(g->px, g->py, 23 * 16 + 8, 3 * 16 + 10);
                if (g->zone == ZONE_VILLAGE && d <= 40 * 40) game_start_cutscene(g, 11);
            }
            break;
        }
        case 10: {
            int d = dist2(g->px, g->py, 23 * 16 + 8, 3 * 16 + 10);
            if (g->zone == ZONE_VILLAGE && d <= 40 * 40) game_start_cutscene(g, 12);
            break;
        }
        default:
            break;
    }
}

/* ====================================================================== */
/*  panel updates (bottom screen)                                          */
/* ====================================================================== */
static void close_panel(Game *g)
{
    g->bot_mode = BOT_HUD;
    g->dlg.active = 0;
    game_sfx(g, SFX_CLICK);
}

/* ----- shop ----- */
static int shop_stock(int tier, int *out)
{
    int n = 0;
    out[n++] = IT_SEED; out[n++] = IT_COOKIE; out[n++] = IT_FURN0; out[n++] = IT_FURN1; out[n++] = IT_FURN2;
    if (tier >= 2) { out[n++] = IT_FURN3; out[n++] = IT_FURN4; out[n++] = IT_FURN5; out[n++] = IT_FURN6; }
    if (tier >= 3) { out[n++] = IT_FURN7; out[n++] = IT_FURN8; out[n++] = IT_FURN9; out[n++] = IT_FURN10; out[n++] = IT_FURN11; }
    return n;
}
static void shop_update(Game *g, const GameInput *in)
{
    int kd = in->keys_down, i;
    int stock[16], ns = shop_stock(g->mart_tier, stock);
    char buf[128];
    if (kd & GK_LEFT) { g->shop_tab = (g->shop_tab + 2) % 3; g->shop_sel = 0; game_sfx(g, SFX_CLICK); }
    if (kd & GK_RIGHT) { g->shop_tab = (g->shop_tab + 1) % 3; g->shop_sel = 0; game_sfx(g, SFX_CLICK); }
    for (i = 0; i < 3; i++) { int x, y, w, h; ui_tab_rect(i, &x, &y, &w, &h); if (hit(in, x, y, w, h)) { g->shop_tab = i; g->shop_sel = 0; game_sfx(g, SFX_CLICK); } }
    { int x, y, w, h; ui_close_rect(&x, &y, &w, &h); if (hit(in, x, y, w, h)) { close_panel(g); return; } if (kd & GK_B) { close_panel(g); return; } }

    if (g->shop_tab == 0) {
        int count = ns, rows = 9, top = list_top(g->shop_sel, count, rows);
        if (kd & GK_UP) g->shop_sel = (g->shop_sel + count - 1) % count;
        if (kd & GK_DOWN) g->shop_sel = (g->shop_sel + 1) % count;
        for (i = 0; i < rows && top + i < count; i++) {
            int x, y, w, h; ui_list_rect(i, &x, &y, &w, &h);
            if (hit(in, x, y, w, h)) g->shop_sel = top + i;
        }
        if (kd & GK_A) {
            int item = stock[g->shop_sel], price = buy_price(g, item);
            if ((int)g->coins >= price) {
                if (bag_add(g, item, 1)) {
                    g->coins -= (uint32_t)price;
                    g->flags |= F_SHOP_BOUGHT;
                    str_copy(buf, "「"); str_cat(buf, item_name_str(item)); str_cat(buf, "」 구매 완료!");
                    game_toast(g, buf);
                    game_sfx(g, SFX_BUY);
                } else { game_toast(g, "주머니가 가득 찼어요!"); game_sfx(g, SFX_ERROR); }
            } else { game_toast(g, "코인이 부족해요!"); game_sfx(g, SFX_ERROR); }
        }
    } else if (g->shop_tab == 1) {
        int slots[16], ns2 = 0;
        for (i = 0; i < BAG_SLOTS; i++) if (g->bag_id[i] != IT_NONE && g->bag_cnt[i] > 0) slots[ns2++] = i;
        if (ns2 == 0) { if ((kd & GK_A) || in->touch_down) { game_toast(g, "팔 아이템이 없어요."); } return; }
        { int rows = 9, top = list_top(g->shop_sel, ns2, rows);
          if (kd & GK_UP) g->shop_sel = (g->shop_sel + ns2 - 1) % ns2;
          if (kd & GK_DOWN) g->shop_sel = (g->shop_sel + 1) % ns2;
          for (i = 0; i < rows && top + i < ns2; i++) {
              int x, y, w, h; ui_list_rect(i, &x, &y, &w, &h);
              if (hit(in, x, y, w, h)) g->shop_sel = top + i;
          }
        }
        if (g->shop_sel >= ns2) g->shop_sel = 0;
        if (kd & GK_A) {
            int slot = slots[g->shop_sel], item = g->bag_id[slot], price = sell_price(g, item);
            bag_take_slot(g, slot);
            g->coins += (uint32_t)price;
            str_copy(buf, "「"); str_cat(buf, item_name_str(item)); str_cat(buf, "」 판매! +");
            str_cat_int(buf, price); str_cat(buf, "코인");
            game_toast(g, buf);
            game_sfx(g, SFX_BUY);
            if (g->shop_sel > 0) g->shop_sel--;
        }
    } else {
        if (kd & GK_A) {
            int tier = g->mart_tier, cost;
            if (tier >= 3) { game_toast(g, "이미 백화점이에요!"); return; }
            cost = (tier == 1) ? 600 : 1500;
            if ((int)g->coins < cost) { game_toast(g, "코인이 부족해요!"); game_sfx(g, SFX_ERROR); return; }
            g->coins -= (uint32_t)cost;
            g->mart_tier++;
            game_toast(g, g->mart_tier == 2 ? "피클 마트가 「슈퍼」로 확장되었어요!" : "피클 마트가 「백화점」으로 확장되었어요!");
            game_sfx(g, SFX_CHAPTER);
        }
    }
}

/* ----- museum ----- */
static void museum_update(Game *g, const GameInput *in)
{
    int kd = in->keys_down, i;
    char buf[128];
    if (kd & GK_LEFT) { g->mus_tab = (g->mus_tab + 2) % 3; g->mus_sel = 0; game_sfx(g, SFX_CLICK); }
    if (kd & GK_RIGHT) { g->mus_tab = (g->mus_tab + 1) % 3; g->mus_sel = 0; game_sfx(g, SFX_CLICK); }
    for (i = 0; i < 3; i++) { int x, y, w, h; ui_tab_rect(i, &x, &y, &w, &h); if (hit(in, x, y, w, h)) { g->mus_tab = i; g->mus_sel = 0; game_sfx(g, SFX_CLICK); } }
    { int x, y, w, h; ui_close_rect(&x, &y, &w, &h); if (hit(in, x, y, w, h)) { close_panel(g); return; } if (kd & GK_B) { close_panel(g); return; } }

    if (g->mus_tab == 0 || g->mus_tab == 1) {
        int slots[16], ns = 0, rows = 9, top;
        for (i = 0; i < BAG_SLOTS; i++) {
            int item = g->bag_id[i];
            if (item == IT_NONE || g->bag_cnt[i] == 0) continue;
            if (g->mus_tab == 0) {
                int k = item_kind_of(item);
                if ((k == IK_FISH || k == IK_BUG || k == IK_FOSSIL) && item != IT_FOSSIL_RAW) slots[ns++] = i;
            } else if (item == IT_FOSSIL_RAW) slots[ns++] = i;
        }
        if (ns == 0) {
            if ((kd & GK_A) || in->touch_down) game_toast(g, g->mus_tab == 0 ? "기증할 물고기·곤충·화석이 없어요." : "감정할 미감정 화석이 없어요.");
            return;
        }
        if (g->mus_sel >= ns) g->mus_sel = ns - 1;
        if (kd & GK_UP) g->mus_sel = (g->mus_sel + ns - 1) % ns;
        if (kd & GK_DOWN) g->mus_sel = (g->mus_sel + 1) % ns;
        top = list_top(g->mus_sel, ns, rows);
        for (i = 0; i < rows && top + i < ns; i++) {
            int x, y, w, h; ui_list_rect(i, &x, &y, &w, &h);
            if (hit(in, x, y, w, h)) g->mus_sel = top + i;
        }
        if (kd & GK_A) {
            int slot = slots[g->mus_sel];
            if (g->mus_tab == 0) donate_item(g, slot);
            else appraise_fossil(g, slot);
            if (g->mus_sel > 0) g->mus_sel--;
        }
    } else {
        if ((kd & GK_A) || in->touch_down) {
            if (g->chapter == 8 && !(g->flags & F_RELIC_SPECIAL) && g->relic_mask == 0x0F) {
                g->bot_mode = BOT_HUD;
                game_start_cutscene(g, 9);
                return;
            }
            uint64_t v = g->dex_done;
            int n = 0;
            while (v) { n += (int)(v & 1ULL); v >>= 1; }
            str_copy(buf, "기증 ");
            str_cat_int(buf, n); str_cat(buf, "/36 · 유물 ");
            str_cat_int(buf, pop16(g->relic_mask & 0x0F)); str_cat(buf, "/4");
            game_toast(g, buf);
        }
    }
}

/* ----- bag ----- */
static void bag_update(Game *g, const GameInput *in)
{
    int kd = in->keys_down;
    int col = g->bag_sel % 4, row = g->bag_sel / 4;
    if (kd & GK_LEFT) { col = (col + 3) % 4; game_sfx(g, SFX_CLICK); }
    if (kd & GK_RIGHT) { col = (col + 1) % 4; game_sfx(g, SFX_CLICK); }
    if (kd & GK_UP) { row = (row + 3) % 4; game_sfx(g, SFX_CLICK); }
    if (kd & GK_DOWN) { row = (row + 1) % 4; game_sfx(g, SFX_CLICK); }
    g->bag_sel = row * 4 + col;
    {
        int i;
        for (i = 0; i < BAG_SLOTS; i++) { int x, y, w, h; bag_slot_rect(i, &x, &y, &w, &h); if (hit(in, x, y, w, h)) g->bag_sel = i; }
    }
    { int x, y, w, h; ui_close_rect(&x, &y, &w, &h); if (hit(in, x, y, w, h)) { if (g->bag_mode == 1) g->bag_mode = 0; close_panel(g); return; } }
    if (kd & GK_B) { if (g->bag_mode == 1) g->bag_mode = 0; close_panel(g); return; }
    if ((kd & GK_A) || (in->touch_down && g->bag_mode == 1)) {
        int slot = g->bag_sel;
        if (g->bag_mode == 1) {
            int cons = g->gift_cons;
            g->bag_mode = 0;
            give_gift(g, cons, slot);
        } else {
            int item = g->bag_id[slot];
            if (item != IT_NONE && g->bag_cnt[slot] > 0) {
                char buf[128];
                str_copy(buf, item_name_str(item));
                str_cat(buf, " x");
                str_cat_int(buf, g->bag_cnt[slot]);
                game_toast(g, buf);
                game_sfx(g, SFX_CLICK);
            }
        }
    }
}

/* ----- dex ----- */
static void dex_update(Game *g, const GameInput *in)
{
    int kd = in->keys_down, i;
    int col = g->dex_sel % 3, row = g->dex_sel / 3;
    if (kd & GK_LEFT) { col = (col + 2) % 3; game_sfx(g, SFX_CLICK); }
    if (kd & GK_RIGHT) { col = (col + 1) % 3; game_sfx(g, SFX_CLICK); }
    if (kd & GK_UP) { row = (row + 11) % 12; game_sfx(g, SFX_CLICK); }
    if (kd & GK_DOWN) { row = (row + 1) % 12; game_sfx(g, SFX_CLICK); }
    g->dex_sel = row * 3 + col;
    g->dex_tab = (g->dex_sel / 12) % 4;
    for (i = 0; i < 4; i++) { int x, y, w, h; dex_tab_rect(i, &x, &y, &w, &h); if (hit(in, x, y, w, h)) { g->dex_sel = i * 12; game_sfx(g, SFX_CLICK); } }
    for (i = 0; i < DEX_COUNT; i++) { int x, y, w, h; dex_cell_rect(i, &x, &y, &w, &h); if (hit(in, x, y, w, h)) { g->dex_sel = i; g->dex_tab = i / 12; game_sfx(g, SFX_CLICK); } }
    if (kd & GK_L) { g->dex_tab = (g->dex_tab + 3) % 4; g->dex_sel = g->dex_tab * 12; }
    if (kd & GK_R) { g->dex_tab = (g->dex_tab + 1) % 4; g->dex_sel = g->dex_tab * 12; }
    { int x, y, w, h; ui_close_rect(&x, &y, &w, &h); if (hit(in, x, y, w, h)) { close_panel(g); return; } }
    if ((kd & GK_B) || (kd & GK_START)) close_panel(g);
}

/* ----- note (촌장 수첩) ----- */
static void note_update(Game *g, const GameInput *in)
{
    int kd = in->keys_down, i;
    if (kd & GK_LEFT) { g->note_page = (g->note_page + 2) % 3; game_sfx(g, SFX_CLICK); }
    if (kd & GK_RIGHT) { g->note_page = (g->note_page + 1) % 3; game_sfx(g, SFX_CLICK); }
    if (kd & GK_L) { g->note_page = (g->note_page + 2) % 3; }
    if (kd & GK_R) { g->note_page = (g->note_page + 1) % 3; }
    for (i = 0; i < 3; i++) { int x, y, w, h; note_tab_rect(i, &x, &y, &w, &h); if (hit(in, x, y, w, h)) { g->note_page = i; game_sfx(g, SFX_CLICK); } }
    { int x, y, w, h; ui_close_rect(&x, &y, &w, &h); if (hit(in, x, y, w, h)) { close_panel(g); return; } }
    if ((kd & GK_B) || (kd & GK_START)) close_panel(g);
}

/* ----- cafe ----- */
static void cafe_update(Game *g, const GameInput *in)
{
    int kd = in->keys_down, i;
    if (kd & GK_B) { close_panel(g); return; }
    if (kd & GK_UP) { g->cafe_row = (g->cafe_row + 3) % 4; game_sfx(g, SFX_CLICK); }
    if (kd & GK_DOWN) { g->cafe_row = (g->cafe_row + 1) % 4; game_sfx(g, SFX_CLICK); }
    if (kd & GK_LEFT) { if (g->cafe_row < 3) { g->cafe_pick[g->cafe_row] = (g->cafe_pick[g->cafe_row] + 2) % 3; game_sfx(g, SFX_CLICK); } }
    if (kd & GK_RIGHT) { if (g->cafe_row < 3) { g->cafe_pick[g->cafe_row] = (g->cafe_pick[g->cafe_row] + 1) % 3; game_sfx(g, SFX_CLICK); } }
    for (i = 0; i < 3; i++) {
        int o;
        for (o = 0; o < 3; o++) { int x, y, w, h; cafe_opt_rect(i, o, &x, &y, &w, &h); if (hit(in, x, y, w, h)) { g->cafe_pick[i] = o; g->cafe_row = i; game_sfx(g, SFX_CLICK); } }
    }
    { int x, y, w, h; cafe_serve_rect(&x, &y, &w, &h);
      if (hit(in, x, y, w, h)) { cafe_serve(g); return; }
    }
    if (kd & GK_A) {
        if (g->cafe_row == 3) cafe_serve(g);
        else { g->cafe_pick[g->cafe_row] = (g->cafe_pick[g->cafe_row] + 1) % 3; game_sfx(g, SFX_CLICK); }
    }
}

/* ----- clothes ----- */
static void clothes_update(Game *g, const GameInput *in)
{
    int kd = in->keys_down, i, o;
    if (kd & GK_B) { close_panel(g); return; }
    if (kd & GK_UP) { g->cloth_row = (g->cloth_row + 2) % 3; g->cloth_sel = (g->cloth_row == 0 ? g->hat : (g->cloth_row == 1 ? g->shirt : g->glasses)); if (g->cloth_sel == 0) g->cloth_sel = 1; game_sfx(g, SFX_CLICK); }
    if (kd & GK_DOWN) { g->cloth_row = (g->cloth_row + 1) % 3; g->cloth_sel = (g->cloth_row == 0 ? g->hat : (g->cloth_row == 1 ? g->shirt : g->glasses)); if (g->cloth_sel == 0) g->cloth_sel = 1; game_sfx(g, SFX_CLICK); }
    if (kd & GK_LEFT) { g->cloth_sel = (g->cloth_sel + 3) % 4; game_sfx(g, SFX_CLICK); }
    if (kd & GK_RIGHT) { g->cloth_sel = (g->cloth_sel + 1) % 4; game_sfx(g, SFX_CLICK); }
    for (i = 0; i < 3; i++) for (o = 0; o < 4; o++) { int x, y, w, h; cloth_opt_rect(i, o, &x, &y, &w, &h); if (hit(in, x, y, w, h)) { g->cloth_row = i; g->cloth_sel = o; game_sfx(g, SFX_CLICK); } }
    if (kd & GK_A) {
        if (g->cloth_row == 0) g->hat = (uint8_t)g->cloth_sel;
        else if (g->cloth_row == 1) g->shirt = (uint8_t)g->cloth_sel;
        else g->glasses = (uint8_t)g->cloth_sel;
        if (g->hat || g->shirt || g->glasses) g->flags |= F_CLOTHES_CHG;
        game_toast(g, "변신 완료! 거울 속 내 모습이 반짝반짝!");
        game_sfx(g, SFX_CHIME);
    }
    { int x, y, w, h; ui_close_rect(&x, &y, &w, &h); if (hit(in, x, y, w, h)) close_panel(g); }
}

/* ----- post office ----- */
static void post_update(Game *g, const GameInput *in)
{
    int kd = in->keys_down, i;
    char buf[128];
    if (kd & GK_LEFT) { g->post_tab = (g->post_tab + 2) % 3; g->post_sel = 0; g->post_stage = 0; game_sfx(g, SFX_CLICK); }
    if (kd & GK_RIGHT) { g->post_tab = (g->post_tab + 1) % 3; g->post_sel = 0; g->post_stage = 0; game_sfx(g, SFX_CLICK); }
    for (i = 0; i < 3; i++) { int x, y, w, h; ui_tab_rect(i, &x, &y, &w, &h); if (hit(in, x, y, w, h)) { g->post_tab = i; g->post_sel = 0; g->post_stage = 0; game_sfx(g, SFX_CLICK); } }
    { int x, y, w, h; ui_close_rect(&x, &y, &w, &h); if (hit(in, x, y, w, h)) { close_panel(g); return; } }
    if (kd & GK_B) {
        if (g->post_stage == 1) { g->post_stage = 0; }
        else close_panel(g);
        return;
    }
    if (g->post_tab == 0) {
        int list[CONS_TOTAL], ns = 0, rows = 9, top;
        for (i = 0; i < CONS_TOTAL; i++) if (npc_active(g, i) && i != CONS_SSANG) list[ns++] = i;
        if (g->post_stage == 0) {
            if (ns == 0) return;
            if (g->post_sel >= ns) g->post_sel = 0;
            if (kd & GK_UP) g->post_sel = (g->post_sel + ns - 1) % ns;
            if (kd & GK_DOWN) g->post_sel = (g->post_sel + 1) % ns;
            top = list_top(g->post_sel, ns, rows);
            for (i = 0; i < rows && top + i < ns; i++) {
                int x, y, w, h; ui_list_rect(i, &x, &y, &w, &h);
                if (hit(in, x, y, w, h)) { g->post_sel = top + i; }
            }
            if (kd & GK_A) { g->post_rec = list[g->post_sel]; g->post_stage = 1; g->post_sel = 0; game_sfx(g, SFX_CLICK); }
        } else {
            if (kd & GK_UP) g->post_sel = (g->post_sel + 2) % 3;
            if (kd & GK_DOWN) g->post_sel = (g->post_sel + 1) % 3;
            for (i = 0; i < 3; i++) { int x, y, w, h; ui_list_rect(i, &x, &y, &w, &h); if (hit(in, x, y, w, h)) g->post_sel = i; }
            if (kd & GK_A) {
                send_letter(g, g->post_rec, g->post_sel);
                g->post_stage = 0;
                g->post_sel = 0;
            }
        }
    } else if (g->post_tab == 1) {
        if (g->mail_n == 0) { if ((kd & GK_A) || in->touch_down) game_toast(g, "아직 받은 편지가 없어요. 주민이나 우체국에 편지를 보내 보세요!"); return; }
        if (g->post_sel >= g->mail_n) g->post_sel = g->mail_n - 1;
        if (kd & GK_UP) g->post_sel = (g->post_sel + g->mail_n - 1) % g->mail_n;
        if (kd & GK_DOWN) g->post_sel = (g->post_sel + 1) % g->mail_n;
        for (i = 0; i < g->mail_n && i < 9; i++) { int x, y, w, h; ui_list_rect(i, &x, &y, &w, &h); if (hit(in, x, y, w, h)) g->post_sel = i; }
        if (kd & GK_A) { int idx = g->post_sel; close_panel(g); read_mail(g, idx); }
    } else {
        { int x, y, w, h;
          bank_btn_rect(0, &x, &y, &w, &h);
          if (hit(in, x, y, w, h) || (kd & GK_A)) {
              int amt = (int)g->coins >= 100 ? 100 : (int)g->coins;
              if (amt > 0) { g->coins -= (uint32_t)amt; g->bank += (uint32_t)amt; str_copy(buf, "예금 완료! 은행 잔고 "); str_cat_int(buf, (int)g->bank); str_cat(buf, "코인"); game_toast(g, buf); game_sfx(g, SFX_BUY); }
          }
          bank_btn_rect(1, &x, &y, &w, &h);
          if (hit(in, x, y, w, h) || (kd & GK_X)) {
              int amt = (int)g->bank >= 100 ? 100 : (int)g->bank;
              if (amt > 0) { g->bank -= (uint32_t)amt; g->coins += (uint32_t)amt; str_copy(buf, "출금 완료! 지갑 "); str_cat_int(buf, (int)g->coins); str_cat(buf, "코인"); game_toast(g, buf); game_sfx(g, SFX_BUY); }
          }
        }
    }
}

static const char *const kMailReply[4][3] = {
    { 0, 0, 0 },
    { "촌장님, 응원해 주셔서 정말 힘이 나요! 오늘도 신나게 지낼게요!", "고마워요! 촌장님 덕분에 마을이 따뜻해졌어요. 조그마한 선물이에요!", "다음 축제 때 꼭 같이 놀아요! 촌장님의 응원 편지 잘 받았어요." },
    { "촌장님, 마음을 담아 편지를 썼어요. 늘 고마워요!", "촌장님께 받은 마음을 다시 전하고 싶어서 답장을 써요!", "함께해 줘서 고마워요. 작은 선물도 같이 보내요!" },
    { "사진을 보내요! 촌장님과 함께한 날들이 제일 소중해요.", "우리 마을에 와 주셔서 정말 고마워요. 영원한 친구예요!", "하트 다섯 개! 촌장님은 제 마음속 최고의 촌장님이에요!" }
};
static void read_mail(Game *g, int idx)
{
    char buf[256];
    int c, tmpl, gift;
    if (idx < 0 || idx >= g->mail_n) return;
    c = g->mail[idx].cons;
    tmpl = g->mail[idx].tmpl;
    gift = g->mail[idx].gift;
    if (!g->mail[idx].read) {
        g->mail[idx].read = 1;
        if (gift > 0 && gift < IT_COUNT) {
            if (bag_add(g, gift, 1)) {
                char b2[128];
                str_copy(b2, "편지와 함께 「"); str_cat(b2, item_name_str(gift)); str_cat(b2, "」이(가) 왔어요!");
                game_toast(g, b2);
            }
        }
    }
    s_copy(buf, (int)sizeof(buf), kMailReply[tmpl % 4][c % 3]);
    game_start_dialogue(g, c >= 0 && c < CONS_TOTAL ? c : -1, 1, buf, DLG_NONE, 0);
}

/* ----- PWP ----- */
static void pwp_update(Game *g, const GameInput *in)
{
    int kd = in->keys_down, kinds[5], n, i;
    char buf[128];
    n = plot_offers(g->pwp_plot, kinds);
    if (kd & GK_B) { close_panel(g); return; }
    { int x, y, w, h; ui_close_rect(&x, &y, &w, &h); if (hit(in, x, y, w, h)) { close_panel(g); return; } }
    if (n <= 0) return;
    if (g->pwp_sel >= n) g->pwp_sel = 0;
    if (kd & GK_UP) g->pwp_sel = (g->pwp_sel + n - 1) % n;
    if (kd & GK_DOWN) g->pwp_sel = (g->pwp_sel + 1) % n;
    for (i = 0; i < n; i++) { int x, y, w, h; ui_list_rect(i, &x, &y, &w, &h); if (hit(in, x, y, w, h)) g->pwp_sel = i; }
    if ((kd & GK_A)) {
        int kind = kinds[g->pwp_sel];
        if (pwp_is_built(g, kind)) { game_toast(g, "이미 완공된 공공사업이에요!"); return; }
        if (build_pwp(g, g->pwp_plot, kind)) {
            close_panel(g);
            sync_residents(g);
        }
        (void)buf;
    }
}

/* ----- house interior ----- */
static void house_update(Game *g, const GameInput *in)
{
    int kd = in->keys_down, i;
    char buf[128];
    int col = g->house_sel % 4, row = g->house_sel / 4;
    if (kd & GK_B) { close_panel(g); return; }
    { int x, y, w, h; ui_close_rect(&x, &y, &w, &h); if (hit(in, x, y, w, h)) { close_panel(g); return; } }
    if (kd & GK_LEFT) { col = (col + 3) % 4; game_sfx(g, SFX_CLICK); }
    if (kd & GK_RIGHT) { col = (col + 1) % 4; game_sfx(g, SFX_CLICK); }
    if (kd & GK_UP) { row = (row + 1) % 2; game_sfx(g, SFX_CLICK); }
    if (kd & GK_DOWN) { row = (row + 1) % 2; game_sfx(g, SFX_CLICK); }
    g->house_sel = row * 4 + col;
    for (i = 0; i < HOUSE_SLOTS; i++) { int x, y, w, h; house_slot_rect(i, &x, &y, &w, &h); if (hit(in, x, y, w, h)) g->house_sel = i; }
    if (kd & GK_A) {
        int s = g->house_sel;
        if (g->house_furn[s] == 0xFF) {
            /* place first furniture from bag */
            int k;
            for (k = 0; k < BAG_SLOTS; k++) {
                if (g->bag_id[k] == IT_NONE || g->bag_cnt[k] == 0) continue;
                if (item_kind_of(g->bag_id[k]) == IK_FURN) {
                    int item = g->bag_id[k];
                    int f = item - IT_FURN0;
                    bag_take_slot(g, k);
                    g->house_furn[s] = (uint8_t)f;
                    str_copy(buf, "「"); str_cat(buf, item_name_str(item)); str_cat(buf, "」을(를) 배치했어요! (A: 회전, X: 치우기)");
                    game_toast(g, buf);
                    game_sfx(g, SFX_BUY);
                    break;
                }
            }
            if (k >= BAG_SLOTS) game_toast(g, "가구가 없어요! 피클 마트에서 사 보세요.");
        } else {
            g->house_rot ^= (uint8_t)(1u << s);
            game_toast(g, "가구를 회전했어요!");
            game_sfx(g, SFX_CLICK);
        }
    }
    if (kd & GK_X) {
        int s = g->house_sel;
        if (g->house_furn[s] != 0xFF) {
            int item = IT_FURN0 + g->house_furn[s];
            if (bag_add(g, item, 1)) {
                g->house_furn[s] = 0xFF;
                str_copy(buf, "「"); str_cat(buf, item_name_str(item)); str_cat(buf, "」을(를) 주머니로 치웠어요.");
                game_toast(g, buf);
                game_sfx(g, SFX_GATHER);
            } else game_toast(g, "주머니가 가득 찼어요!");
        }
    }
}

/* ----- island medal exchange ----- */
static void island_update(Game *g, const GameInput *in)
{
    int kd = in->keys_down, i;
    char buf[128];
    (void)buf;
    if (kd & GK_B) { close_panel(g); return; }
    { int x, y, w, h; ui_close_rect(&x, &y, &w, &h); if (hit(in, x, y, w, h)) { close_panel(g); return; } }
    if (kd & GK_UP) g->isl_sel = (g->isl_sel + 2) % 3;
    if (kd & GK_DOWN) g->isl_sel = (g->isl_sel + 1) % 3;
    for (i = 0; i < 3; i++) { int x, y, w, h; ui_list_rect(i, &x, &y, &w, &h); if (hit(in, x, y, w, h)) g->isl_sel = i; }
    if (kd & GK_A) {
        static const int items[3] = { IT_RELIC2, IT_COCONUT, IT_FURN10 };
        static const char *const names[3] = { "달빛 한지 (조합 유물)", "야자열매", "해먹 (가구)" };
        static const int cost[3] = { 2, 1, 4 };
        int item = items[g->isl_sel];
        if (g->isl_sel == 0) {
            if (g->relic_mask & 4u) { game_toast(g, "이미 달빛 한지를 가지고 있어요!"); return; }
            if (g->chapter < 8) { game_toast(g, "아직 교환할 수 없어요. (제8장부터)"); return; }
        }
        if (g->medals < cost[g->isl_sel]) { game_toast(g, "메달이 부족해요!"); game_sfx(g, SFX_ERROR); return; }
        game_start_dialogue(g, -1, 0, "", DLG_MEDAL_RELIC, item);
        g->dlg.nchoice = 2;
        g->dlg.text[0] = 0; g->dlg.text_len = 0; g->dlg.shown = 0;
        str_copy(buf, "「"); str_cat(buf, names[g->isl_sel]); str_cat(buf, "」 — 메달 ");
        str_cat_int(buf, cost[g->isl_sel]); str_cat(buf, "개와 교환할까요?");
        s_copy(g->dlg.text, (int)sizeof(g->dlg.text), buf);
        g->dlg.text_len = nl_utf8_count(g->dlg.text);
        s_copy(g->dlg.choice[0], DLG_CHOICE_CAP, "교환!");
        s_copy(g->dlg.choice[1], DLG_CHOICE_CAP, "취소");
        g->dlg.sel = 0;
    }
}

/* ----- ordinance panel ----- */
static void ord_update(Game *g, const GameInput *in)
{
    int kd = in->keys_down, i;
    if (kd & GK_B) { close_panel(g); return; }
    { int x, y, w, h; ui_close_rect(&x, &y, &w, &h); if (hit(in, x, y, w, h)) { close_panel(g); return; } }
    if (g->ord_sel < 1 || g->ord_sel > 4) g->ord_sel = 1;
    if (kd & GK_UP) g->ord_sel = (g->ord_sel <= 1) ? 4 : g->ord_sel - 1;
    if (kd & GK_DOWN) g->ord_sel = (g->ord_sel >= 4) ? 1 : g->ord_sel + 1;
    {
        int sel = g->ord_sel - 1; if (sel < 0) sel = 0; if (sel > 3) sel = 3;
        for (i = 0; i < 4; i++) { int x, y, w, h; ui_list_rect(i, &x, &y, &w, &h); if (hit(in, x, y, w, h)) { sel = i; g->ord_sel = i + 1; } }
        if (kd & GK_A) {
            int first = (g->ordinance == ORD_NONE) && !(g->flags & F_ORD_SET);
            g->ordinance = (uint8_t)(sel + 1);
            if (first) {
                g->flags |= F_ORD_SET;
                g->coins += 500;
                game_toast(g, "조례 선포 지원금 500코인! 이제 마을의 새 조례가 시행돼요.");
                game_sfx(g, SFX_CHAPTER);
            } else {
                game_toast(g, "조례를 바꿨어요!");
                game_sfx(g, SFX_CHIME);
            }
            if (g->ordinance == ORD_BEAUTY) { int k; for (k = 0; k < g->weed_n; k++) g->weeds[k].on = 0; g->weed_n = 0; }
            close_panel(g);
        }
    }
}

static void update_panel(Game *g, const GameInput *in)
{
    switch (g->bot_mode) {
        case BOT_FISH: do_fishing_update(g, in); break;
        case BOT_BAG: bag_update(g, in); break;
        case BOT_DEX: dex_update(g, in); break;
        case BOT_NOTE: note_update(g, in); break;
        case BOT_SHOP: shop_update(g, in); break;
        case BOT_MUSEUM: museum_update(g, in); break;
        case BOT_CAFE: cafe_update(g, in); break;
        case BOT_CLOTHES: clothes_update(g, in); break;
        case BOT_POST: post_update(g, in); break;
        case BOT_PWP: pwp_update(g, in); break;
        case BOT_HOUSE: house_update(g, in); break;
        case BOT_ISLAND: island_update(g, in); break;
        case BOT_ORD: ord_update(g, in); break;
        default: close_panel(g); break;
    }
}

/* ====================================================================== */
/*  picker (name / town / hat colour)                                      */
/* ====================================================================== */
static int picker_is_color(int for_kind) { return for_kind == 2 || for_kind == 5; }

static void picker_commit(Game *g)
{
    int f = g->picker_for;
    if (f == 0 || f == 3) s_copy(g->player_name, (int)sizeof(g->player_name), g->picker_buf[0] ? g->picker_buf : "촌장");
    else if (f == 1 || f == 4) s_copy(g->town_name, (int)sizeof(g->town_name), g->picker_buf[0] ? g->picker_buf : "피클의 숲");
    else g->player_color = (uint8_t)g->picker_color;
    if (g->cs.active) {
        int cm = f >= 3 ? f - 2 : f + 1;   /* cutscene input mode 1..3 */
        game_input_done(g, cm);
    } else {
        g->bot_mode = BOT_HUD;
    }
}

static void picker_update(Game *g, const GameInput *in)
{
    int kd = in->keys_down, i;
    if (picker_is_color(g->picker_for)) {
        if (kd & GK_LEFT) { g->picker_color = (g->picker_color + PC_COUNT - 1) % PC_COUNT; game_sfx(g, SFX_CLICK); }
        if (kd & GK_RIGHT) { g->picker_color = (g->picker_color + 1) % PC_COUNT; game_sfx(g, SFX_CLICK); }
        for (i = 0; i < PC_COUNT; i++) { int x, y, w, h; picker_color_rect(i, &x, &y, &w, &h); if (hit(in, x, y, w, h)) { g->picker_color = i; game_sfx(g, SFX_CLICK); } }
        { int x, y, w, h; picker_ctrl_rect(1, &x, &y, &w, &h); if (hit(in, x, y, w, h) || (kd & GK_A) || (kd & GK_START)) { game_sfx(g, SFX_CLICK); picker_commit(g); } }
        return;
    }
    {
        int cols = 5, total = 23;
        int sel = nl_clamp(g->picker_sel, 0, total - 1);
        if (kd & GK_LEFT) { sel = (sel % cols == 0) ? sel : sel - 1; game_sfx(g, SFX_CLICK); }
        if (kd & GK_RIGHT) { sel = (sel % cols == cols - 1) ? sel : sel + 1; game_sfx(g, SFX_CLICK); }
        if (kd & GK_UP) { if (sel < 20) { if (sel >= cols) sel -= cols; else sel = 21; } else sel = 19; game_sfx(g, SFX_CLICK); }
        if (kd & GK_DOWN) { if (sel < 20) { if (sel + cols < 20) sel += cols; else sel = 21; } else sel = 0; game_sfx(g, SFX_CLICK); }
        for (i = 0; i < 20; i++) { int x, y, w, h; picker_tile_rect(i, &x, &y, &w, &h); if (hit(in, x, y, w, h)) sel = i; }
        for (i = 0; i < 3; i++) { int x, y, w, h; picker_ctrl_rect(i, &x, &y, &w, &h); if (hit(in, x, y, w, h)) sel = 20 + i; }
        g->picker_sel = sel;
        if (kd & GK_A) {
            if (sel < 20) {
                const char *lab = picker_tile_label(g->picker_for, sel);
                int len = 0;
                if (str_len(lab) <= 3 * 3 && g->picker_len + str_len(lab) < SAVE_NAME_CAP - 1) {
                    len = str_len(lab);
                    int k; for (k = 0; k < len; k++) g->picker_buf[g->picker_len++] = lab[k];
                    g->picker_buf[g->picker_len] = 0;
                    game_sfx(g, SFX_TALK);
                }
            } else if (sel == 20) {
                int len = str_len(g->picker_buf);
                if (len > 0) { int k = len - 1; while (k > 0 && ((unsigned char)g->picker_buf[k] & 0xC0u) == 0x80u) k--; g->picker_len = k; g->picker_buf[k] = 0; game_sfx(g, SFX_CLICK); }
            } else if (sel == 21) { game_sfx(g, SFX_CHIME); picker_commit(g); }
            else { /* 취소: keep default */ game_sfx(g, SFX_CLICK); picker_commit(g); }
        }
    }
}

/* ====================================================================== */
/*  title / credits                                                        */
/* ====================================================================== */
static void update_title(Game *g, const GameInput *in)
{
    int kd = in->keys_down, i;
    if (kd & GK_UP) { g->title_sel = (g->title_sel + 2) % 3; game_sfx(g, SFX_CLICK); }
    if (kd & GK_DOWN) { g->title_sel = (g->title_sel + 1) % 3; game_sfx(g, SFX_CLICK); }
    for (i = 0; i < 3; i++) { int x, y, w, h; title_btn_rect(i, &x, &y, &w, &h); if (in->touch_down && in->tx >= x && in->tx < x + w && in->ty >= y && in->ty < y + h) g->title_sel = i; }
    if ((kd & GK_A) || (kd & GK_START) || (in->touch_down && g->title_sel >= 0)) {
        if (in->touch_down) {
            int ok = 0;
            for (i = 0; i < 3; i++) { int x, y, w, h; title_btn_rect(i, &x, &y, &w, &h); if (in->tx >= x && in->tx < x + w && in->ty >= y && in->ty < y + h) { g->title_sel = i; ok = 1; } }
            if (!ok) return;
        }
        if (g->title_sel == 0) { game_sfx(g, SFX_CHAPTER); game_new_game(g); }
        else if (g->title_sel == 1) { if (g->save_loaded) { game_continue(g); } else { game_sfx(g, SFX_ERROR); } }
        else { g->flags ^= F_SOUND; game_sfx(g, SFX_CLICK); if (!(g->flags & F_SOUND)) { g->sfx_n = 0; } }
    }
}

static void update_credits(Game *g, const GameInput *in)
{
    int kd = in->keys_down;
    g->credits_timer += ((kd & GK_A) || in->touch) ? 6 : 2;
    if (g->frames % 14 == 0) {
        if (g->part_n < PART_MAX) {
            g->parts[g->part_n].x = (int)(prnd(g) % 256u);
            g->parts[g->part_n].y = 40 + (int)(prnd(g) % 80u);
            g->parts[g->part_n].vx = 0; g->parts[g->part_n].vy = 0;
            g->parts[g->part_n].life = 24;
            g->parts[g->part_n].col = (int)RGB8(255, 200 + (int)(prnd(g) % 56u), 120);
            g->parts[g->part_n].kind = 1;
            g->part_n++;
        }
        game_sfx(g, SFX_FIREWORK);
    }
    if (g->credits_timer >= CREDITS_LEN) {
        g->bot_mode = BOT_HUD;
        g->credits_timer = 0;
        game_toast(g, "자유 놀이 개방! 15피클과 함께 무한 라이프를 즐겨요!");
        g->save_request = 1;
        g->save_dirty = 1;
        game_sfx(g, SFX_CHAPTER);
    }
}

/* ====================================================================== */
/*  world update                                                           */
/* ====================================================================== */
static void check_transitions(Game *g)
{
    int tx = g->px >> 4, ty = g->py >> 4;
    char c;
    if (g->zone == ZONE_VILLAGE) {
        c = (char)map_char(g, ZONE_VILLAGE, tx, ty);
        if (c == 'r' && ty == 0) {
            if (g->flags & F_MAIN_OPEN) {
                g->zone = ZONE_MAIN;
                zone_spawn(ZONE_MAIN, &g->px, &g->py);
                g->pdir = 1;
                g->cam_x_q8 = g->px << 8;
                spawn_bugs(g);
                game_toast(g, "상점가에 도착했어요!");
                game_sfx(g, SFX_OPEN);
            } else {
                g->py = 1 * 16 + 14;
            }
        } else if (c == 'p' && ty == 19) {
            if (g->flags & F_ISLAND_OPEN) {
                g->zone = ZONE_ISLAND;
                zone_spawn(ZONE_ISLAND, &g->px, &g->py);
                g->pdir = 1;
                g->cam_x_q8 = g->px << 8;
                spawn_bugs(g);
                game_toast(g, "420 열대섬에 도착했어요!");
                game_sfx(g, SFX_OPEN);
            } else if (g->chapter >= 7) {
                g->py = 18 * 16 + 12;
                game_start_cutscene(g, 8);
            } else {
                g->py = 18 * 16 + 12;
                game_toast(g, "먼 바다예요. 나룻배가 아직 준비되지 않았어요.");
            }
        }
    } else if (g->zone == ZONE_MAIN) {
        c = (char)map_char(g, ZONE_MAIN, tx, ty);
        if (c == 'r' && ty == 9) {
            g->zone = ZONE_VILLAGE;
            g->px = 13 * 16 + 8; g->py = 1 * 16 + 12;
            g->pdir = 0;
            g->cam_x_q8 = g->px << 8;
            spawn_bugs(g);
            game_sfx(g, SFX_OPEN);
        }
    } else if (g->zone == ZONE_ISLAND) {
        if (ty == 13 && (tx == 7 || tx == 8)) {
            g->zone = ZONE_VILLAGE;
            g->px = 13 * 16 + 8; g->py = 17 * 16 + 12;
            g->pdir = 1;
            g->cam_x_q8 = g->px << 8;
            spawn_bugs(g);
            game_toast(g, "마을 남쪽 해변으로 돌아왔어요!");
            game_sfx(g, SFX_OPEN);
        }
    }
}

static void update_action_ctx(Game *g)
{
    int arg = 0, kind = game_get_action(g, &arg);
    int wx = g->px, wy = g->py - 10;
    g->act_kind = kind; g->act_arg = arg;
    switch (kind) {
        case ACT_NPC: npc_world_pos(g, arg, &wx, &wy); break;
        case ACT_DOOR: { const StructDef *sd = struct_get(g, g->zone, arg); if (sd) { wx = sd->door_tx * 16 + 8; wy = sd->door_ty * 16 + 6; } break; }
        case ACT_PLOT: plot_center(g, arg, &wx, &wy); break;
        case ACT_TOUR: case ACT_MEDAL: {
            int i;
            for (i = 0; i < struct_count_zone(g->zone); i++) {
                const StructDef *sd = struct_get(g, g->zone, i);
                if (!sd) continue;
                if (kind == ACT_TOUR && sd->kind == STR_BOOTH && sd->arg == arg) { wx = sd->tx * 16 + 8; wy = sd->ty * 16 + 8; }
                if (kind == ACT_MEDAL && sd->kind == STR_STAND) { wx = sd->tx * 16 + 8; wy = sd->ty * 16 + 8; }
            }
            break;
        }
        case ACT_CAMP: { int i; for (i = 0; i < PWP_FREE_PLOTS; i++) if (g->plot_pwp[i] == PWP_CAMP) plot_center(g, i, &wx, &wy); break; }
        case ACT_DIG: if (arg >= 0 && arg < g->dig_n) { wx = g->digspots[arg].tx * 16 + 8; wy = g->digspots[arg].ty * 16 + 8; } break;
        case ACT_WEED: if (arg >= 0 && arg < g->weed_n) { wx = g->weeds[arg].tx * 16 + 8; wy = g->weeds[arg].ty * 16 + 8; } break;
        case ACT_BUG: if (arg >= 0 && arg < g->bug_n) { wx = g->bugs[arg].x; wy = g->bugs[arg].y; } break;
        case ACT_TREE: { int tx, ty; fruit_tree_tile(arg, &tx, &ty, 0); wx = tx * 16 + 8; wy = ty * 16 + 8; break; }
        case ACT_SOIL: case ACT_FLOWER: flower_screen_pos(arg, &wx, &wy); break;
        case ACT_FISH: case ACT_WATER: { int fx, fy; facing_tile(g, &fx, &fy); wx = fx * 16 + 8; wy = fy * 16 + 8; break; }
        default: break;
    }
    g->act_wx = wx; g->act_wy = wy;
}

static void update_world(Game *g, const GameInput *in)
{
    int kd = in->keys_down, kh = in->keys_held, i;
    int dx = 0, dy = 0;
    char buf[128];

    if (kd & GK_L) { g->tool = (uint8_t)((g->tool + TOOL_COUNT - 1) % TOOL_COUNT); game_sfx(g, SFX_CLICK);
        { static const char *const tn[4] = { "낚싯대", "잠자리채", "삽", "물뿌리개" }; str_copy(buf, "도구: "); str_cat(buf, tn[g->tool]); game_toast(g, buf); } }
    if (kd & GK_R) { g->tool = (uint8_t)((g->tool + 1) % TOOL_COUNT); game_sfx(g, SFX_CLICK);
        { static const char *const tn[4] = { "낚싯대", "잠자리채", "삽", "물뿌리개" }; str_copy(buf, "도구: "); str_cat(buf, tn[g->tool]); game_toast(g, buf); } }
    if (kd & GK_START) { open_panel(g, BOT_NOTE); return; }
    if (kd & GK_Y) { open_panel(g, BOT_BAG); return; }
    if (kd & GK_X) { open_panel(g, BOT_DEX); return; }
    if (kd & GK_SELECT) { g->save_request = 1; g->save_manual = 1; }

    /* touch HUD */
    for (i = 0; i < TOOL_COUNT; i++) { int x, y, w, h; hud_tool_rect(i, &x, &y, &w, &h); if (hit(in, x, y, w, h)) { g->tool = (uint8_t)i; game_sfx(g, SFX_CLICK); } }
    for (i = 0; i < 4; i++) {
        int x, y, w, h; hud_btn_rect(i, &x, &y, &w, &h);
        if (hit(in, x, y, w, h)) {
            if (i == 0) { open_panel(g, BOT_BAG); return; }
            if (i == 1) { open_panel(g, BOT_DEX); return; }
            if (i == 2) { open_panel(g, BOT_NOTE); return; }
            if (i == 3) { if (g->save_available) { g->save_request = 1; g->save_manual = 1; } else game_toast(g, "SD 카드가 없어 저장할 수 없어요 (RAM 모드)"); }
        }
    }

    if (kd & GK_A) {
        game_action(g);
        if (g->bot_mode != BOT_HUD || g->dlg.active || g->cs.active) return;
    }

    if (kh & GK_LEFT) { dx = -1; g->pdir = 2; }
    else if (kh & GK_RIGHT) { dx = 1; g->pdir = 3; }
    if (kh & GK_UP) { dy = -1; g->pdir = 1; }
    else if (kh & GK_DOWN) { dy = 1; g->pdir = 0; }

    g->moving = (dx != 0 || dy != 0);
    if (dx != 0) {
        int step;
        g->stepx_acc += PLAYER_SPEED_Q8;
        step = g->stepx_acc >> 8;
        g->stepx_acc &= 255;
        if (step > 0) {
            int nx = g->px + dx * step;
            if (tile_walkable_px(g, g->zone, nx, g->py)) g->px = nx;
            else g->stepx_acc = 0;
        }
    }
    if (dy != 0) {
        int step;
        g->stepy_acc += PLAYER_SPEED_Q8;
        step = g->stepy_acc >> 8;
        g->stepy_acc &= 255;
        if (step > 0) {
            int ny = g->py + dy * step;
            if (tile_walkable_px(g, g->zone, g->px, ny)) g->py = ny;
            else g->stepy_acc = 0;
        }
    }
    if (g->moving) {
        g->pwalk_timer++;
        if (g->pwalk_timer >= 8) { g->pwalk_timer = 0; g->pwalk ^= 1; if (g->pwalk) game_sfx(g, SFX_STEP); }
    } else {
        g->pwalk_timer = 0;
    }

    /* camera smoothing */
    {
        int target = g->px << 8;
        if (g->camera_snap) { g->cam_x_q8 = target; g->camera_snap = 0; }
        else g->cam_x_q8 += (target - g->cam_x_q8) >> 2;
    }

    check_transitions(g);
    if (g->bot_mode == BOT_HUD && !g->dlg.active && !g->cs.active) update_action_ctx(g);
}

static void update_bugs(Game *g)
{
    int i;
    for (i = 0; i < g->bug_n; i++) {
        if (!g->bugs[i].alive) continue;
        g->bugs[i].hop++;
    }
}
static void update_particles(Game *g)
{
    int i, j = 0;
    for (i = 0; i < g->part_n; i++) {
        Particle *p = &g->parts[i];
        if (p->life <= 0) continue;
        p->life--;
        p->x += p->vx; p->y += p->vy;
        if (p->kind == 1) p->vy++;
        if (p->life > 0) g->parts[j++] = *p;
    }
    g->part_n = j;
}

static void pop_movein(Game *g)
{
    if (g->movein_show_frames > 0) return;
    if (g->movein_n <= 0) return;
    g->movein_show_cons = g->movein_q[0];
    g->movein_show_frames = 210;
    {
        int i;
        for (i = 1; i < g->movein_n; i++) g->movein_q[i - 1] = g->movein_q[i];
        g->movein_n--;
    }
    game_sfx(g, SFX_CHAPTER);
    fly_particles(g);
}

void game_update(Game *g, const GameInput *in)
{
    g->frames++;
    if (g->toast_frames > 0) g->toast_frames--;
    if (g->chapter_banner_frames > 0) g->chapter_banner_frames--;
    if (g->movein_show_frames > 0) g->movein_show_frames--;
    update_particles(g);
    if (g->cafe_fb_frames > 0) g->cafe_fb_frames--;

    if (g->state == ST_TITLE) { update_title(g, in); return; }

    if (g->cs.active) {
        /* cutscene engine lives in cutscene.c */
        cutscene_update(g, in);
        if (g->bot_mode == BOT_PICKER) picker_update(g, in);
        return;
    }
    if (g->bot_mode == BOT_CREDITS) { update_credits(g, in); return; }

    /* day time */
    if (!g->dlg.active) {
        g->day_time++;
        if (g->day_time >= DAY_CYCLE) {
            do_sleep(g);
        }
    }
    update_bugs(g);
    pop_movein(g);

    if (g->dlg.active) { update_dialogue(g, in); check_progress(g); return; }
    if (g->bot_mode == BOT_PICKER) { picker_update(g, in); return; }

    if (g->bot_mode == BOT_HUD) {
        update_world(g, in);
    } else {
        /* tour timer runs while panels are open too */
        update_panel(g, in);
    }
    if (g->tour_kind >= 0 && g->bot_mode != BOT_CREDITS) {
        g->tour_frames--;
        if (g->tour_frames <= 0) {
            g->tour_kind = -1;
            game_toast(g, "시간 초과! 다음에 다시 도전해요.");
            game_sfx(g, SFX_ERROR);
        }
    }
    check_progress(g);
    sync_residents(g);
}

/* ====================================================================== */
/*  render dispatch                                                        */
/* ====================================================================== */
void game_render_top(const Game *g, uint16_t *fb)
{
    if (g->state == ST_TITLE) { ui_render_title_top(g, fb); return; }
    if (g->cs.active) { render_cutscene_top(g, fb); return; }
    if (g->bot_mode == BOT_CREDITS) { render_credits_top(g, fb); return; }
    render_world_top(g, fb);
}
void game_render_bottom(const Game *g, uint16_t *fb)
{
    if (g->state == ST_TITLE) { ui_render_title_bottom(g, fb); return; }
    if (g->cs.active) { if (g->bot_mode == BOT_PICKER) ui_render_bottom(g, fb); else ui_render_cutscene_bottom(g, fb); return; }
    if (g->bot_mode == BOT_CREDITS) { ui_render_credits_bottom(g, fb); return; }
    if (g->dlg.active) { ui_render_dialogue_bottom(g, fb); return; }
    ui_render_bottom(g, fb);
}

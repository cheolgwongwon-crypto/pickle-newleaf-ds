/*
 * ui.c - PICKLE FOREST: NEW LEAF DS bottom-screen UI:
 * title, HUD (minimap / town notebook / tool bar), dialogue & cutscene
 * dialogue boxes, fishing, bag, encyclopedia, note, shop, museum, cafe,
 * clothes, post office, PWP, house interior, island exchange, picker,
 * credits.
 */
#include <string.h>
#include "game.h"
#include "font_kr.h"

static const uint16_t C_BG = RGB8(16, 24, 44);
static const uint16_t C_PANEL = RGB8(26, 40, 68);
static const uint16_t C_PANEL2 = RGB8(40, 60, 96);
static const uint16_t C_BORDER = RGB8(96, 160, 214);
static const uint16_t C_TEXT = RGB8(240, 246, 255);
static const uint16_t C_DIM = RGB8(150, 170, 204);
static const uint16_t C_GOLD = RGB8(255, 214, 90);
static const uint16_t C_GREEN = RGB8(120, 230, 150);
static const uint16_t C_PINK = RGB8(255, 140, 180);
static const uint16_t C_RED = RGB8(240, 96, 96);
static const uint16_t C_WHITE = RGB8(255, 255, 255);
static const uint16_t C_DARK = RGB8(12, 18, 32);

/* ------------------------------------------------------------ rects ----- */
void hud_tool_rect(int idx, int *x, int *y, int *w, int *h)
{
    if (x) *x = 4 + idx * 62;
    if (y) *y = 132;
    if (w) *w = 56;
    if (h) *h = 26;
}
void hud_btn_rect(int idx, int *x, int *y, int *w, int *h)
{
    if (x) *x = 4 + idx * 62;
    if (y) *y = 162;
    if (w) *w = 58;
    if (h) *h = 26;
}
void title_btn_rect(int idx, int *x, int *y, int *w, int *h)
{
    if (x) *x = 44;
    if (y) *y = 44 + idx * 40;
    if (w) *w = 168;
    if (h) *h = 32;
}
void bag_slot_rect(int idx, int *x, int *y, int *w, int *h)
{
    if (x) *x = 6 + (idx % 4) * 62;
    if (y) *y = 26 + (idx / 4) * 36;
    if (w) *w = 58;
    if (h) *h = 32;
}
void dex_cell_rect(int idx, int *x, int *y, int *w, int *h)
{
    if (x) *x = 4 + (idx % 3) * 84;
    if (y) *y = 34 + (idx / 3) * 12;
    if (w) *w = 82;
    if (h) *h = 11;
}
void note_tab_rect(int idx, int *x, int *y, int *w, int *h)
{
    if (x) *x = 4 + idx * 84;
    if (y) *y = 16;
    if (w) *w = 82;
    if (h) *h = 16;
}
void ui_close_rect(int *x, int *y, int *w, int *h)
{
    if (x) *x = 222;
    if (y) *y = 2;
    if (w) *w = 30;
    if (h) *h = 14;
}
void ui_tab_rect(int idx, int *x, int *y, int *w, int *h)
{
    if (x) *x = 4 + idx * 62;
    if (y) *y = 16;
    if (w) *w = 60;
    if (h) *h = 15;
}
void ui_list_rect(int idx, int *x, int *y, int *w, int *h)
{
    if (x) *x = 4;
    if (y) *y = 34 + idx * 15;
    if (w) *w = 220;
    if (h) *h = 14;
}
void dex_tab_rect(int idx, int *x, int *y, int *w, int *h)
{
    if (x) *x = 4 + idx * 62;
    if (y) *y = 16;
    if (w) *w = 60;
    if (h) *h = 15;
}
void cafe_opt_rect(int row, int opt, int *x, int *y, int *w, int *h)
{
    if (x) *x = 78 + opt * 58;
    if (y) *y = 58 + row * 28;
    if (w) *w = 54;
    if (h) *h = 22;
}
void cafe_serve_rect(int *x, int *y, int *w, int *h)
{
    if (x) *x = 78;
    if (y) *y = 146;
    if (w) *w = 170;
    if (h) *h = 26;
}
void cloth_opt_rect(int row, int opt, int *x, int *y, int *w, int *h)
{
    if (x) *x = 58 + opt * 48;
    if (y) *y = 40 + row * 40;
    if (w) *w = 44;
    if (h) *h = 32;
}
void bank_btn_rect(int idx, int *x, int *y, int *w, int *h)
{
    if (x) *x = 36 + idx * 100;
    if (y) *y = 112;
    if (w) *w = 84;
    if (h) *h = 36;
}
void house_slot_rect(int idx, int *x, int *y, int *w, int *h)
{
    if (x) *x = 22 + (idx % 4) * 54;
    if (y) *y = 44 + (idx / 4) * 54;
    if (w) *w = 50;
    if (h) *h = 48;
}
void picker_tile_rect(int idx, int *x, int *y, int *w, int *h)
{
    if (x) *x = 8 + (idx % 5) * 48;
    if (y) *y = 46 + (idx / 5) * 24;
    if (w) *w = 45;
    if (h) *h = 21;
}
void picker_ctrl_rect(int idx, int *x, int *y, int *w, int *h)
{
    if (x) *x = 10 + idx * 80;
    if (y) *y = 154;
    if (w) *w = 76;
    if (h) *h = 26;
}
void picker_color_rect(int idx, int *x, int *y, int *w, int *h)
{
    if (x) *x = 26 + idx * 52;
    if (y) *y = 74;
    if (w) *w = 46;
    if (h) *h = 46;
}

/* ------------------------------------------------------------ helpers --- */
static void panel_bg(uint16_t *fb, const char *title)
{
    gfx_clear(fb, C_BG);
    gfx_fill_rect(fb, 0, 0, SCREEN_W, 14, C_PANEL2);
    if (title) gfx_text(fb, 6, 2, title, C_TEXT, 1);
    {
        int x, y, w, h;
        ui_close_rect(&x, &y, &w, &h);
        gfx_fill_round_rect(fb, x, y, w, h, 4, C_BORDER);
        gfx_fill_round_rect(fb, x + 1, y + 1, w - 2, h - 2, 3, C_PANEL);
        gfx_text_center(fb, x + w / 2, y + 2, "X", C_TEXT, 1);
    }
}
static void draw_box(uint16_t *fb, int x, int y, int w, int h, int selected)
{
    gfx_fill_round_rect(fb, x, y, w, h, 3, selected ? C_GOLD : C_BORDER);
    gfx_fill_round_rect(fb, x + 1, y + 1, w - 2, h - 2, 2, selected ? C_PANEL2 : C_PANEL);
}
static void draw_tabs(uint16_t *fb, const char *const *names, int n, int active)
{
    int i;
    for (i = 0; i < n; i++) {
        int x, y, w, h;
        ui_tab_rect(i, &x, &y, &w, &h);
        gfx_fill_round_rect(fb, x, y, w, h, 3, i == active ? C_GOLD : C_BORDER);
        gfx_fill_round_rect(fb, x + 1, y + 1, w - 2, h - 2, 2, i == active ? C_PANEL2 : C_PANEL);
        gfx_text_center(fb, x + w / 2, y + 3, names[i], i == active ? C_GOLD : C_DIM, 1);
    }
}
static void draw_wrapped(uint16_t *fb, int x, int y, int maxw, const char *text, int shown, uint16_t col, int lh, int maxlines)
{
    char part[400];
    char lines[10][72];
    int n = 0, total, i;
    const char *p = text;
    if (shown >= 0) {
        int cnt = 0;
        while (*p && cnt < shown) {
            int len = nl_seq_len(p);
            int k;
            for (k = 0; k < len && n < (int)sizeof(part) - 1; k++) part[n++] = *p++;
            cnt++;
        }
    } else {
        while (*p && n < (int)sizeof(part) - 1) part[n++] = *p++;
    }
    part[n] = 0;
    total = game_text_wrap(part, maxw, lines, maxlines);
    if (total > maxlines) total = maxlines;
    for (i = 0; i < total; i++) gfx_text(fb, x, y + i * lh, lines[i], col, 1);
}
static void draw_hearts(uint16_t *fb, int x, int y, int n)
{
    char b[16];
    int i;
    for (i = 0; i < n; i++) b[i] = 'x';
    for (i = 0; i < n; i++) {
        gfx_fill_circle(fb, x + i * 8, y + 4, 3, RGB8(255, 110, 150));
        gfx_fill_circle(fb, x + i * 8 + 4, y + 4, 3, RGB8(255, 110, 150));
        gfx_fill_tri(fb, x + i * 8 - 3, y + 5, x + i * 8 + 7, y + 5, x + i * 8 + 2, y + 10, RGB8(255, 110, 150));
    }
}
static void draw_jamo_badge(uint16_t *fb, int cons, int cx, int cy, int r)
{
    int c = nl_clamp(cons, 0, CONS_TOTAL - 1);
    uint16_t col = RGB8(cons_rgb[c][0], cons_rgb[c][1], cons_rgb[c][2]);
    gfx_fill_circle(fb, cx, cy, r + 1, RGB8(30, 34, 50));
    gfx_fill_circle(fb, cx, cy, r, col);
    gfx_jamo_big(fb, cx - 5, cy - 5, c, 1, C_DARK, 0);
}
static void draw_portrait(uint16_t *fb, int cons, int expr, int x, int y)
{
    int c = nl_clamp(cons, 0, CONS_TOTAL - 1);
    uint16_t col = RGB8(cons_rgb[c][0], cons_rgb[c][1], cons_rgb[c][2]);
    (void)expr;
    gfx_fill_round_rect(fb, x, y, 44, 44, 8, C_GOLD);
    gfx_fill_round_rect(fb, x + 1, y + 1, 42, 42, 7, col);
    gfx_jamo_big(fb, x + 7, y + 7, c, 3, C_WHITE, C_DARK);
}

/* ====================================================================== */
/*  title                                                                  */
/* ====================================================================== */
void ui_render_title_top(const Game *g, uint16_t *fb)
{
    int y, i;
    for (y = 0; y < SCREEN_H; y++) {
        uint16_t c;
        if (y < 90) c = gfx_mix(RGB8(40, 80, 170), RGB8(120, 190, 250), (y * 16) / 90);
        else c = gfx_mix(RGB8(120, 190, 250), RGB8(210, 240, 220), ((y - 90) * 16) / 102);
        gfx_hline(fb, 0, SCREEN_W - 1, y, c);
    }
    for (i = 0; i < 40; i++) {
        uint32_t h = (uint32_t)(i * 977 + 13);
        h ^= h >> 16; h *= 0x7feb352du; h ^= h >> 15;
        gfx_pixel(fb, (int)(h % SCREEN_W), (int)((h >> 9) % 70), RGB8(220, 236, 255));
    }
    gfx_fill_circle(fb, 206, 40, 20, RGB8(255, 246, 190));
    gfx_fill_circle(fb, 206, 40, 14, RGB8(255, 236, 120));
    /* rolling hill */
    for (y = 110; y < SCREEN_H; y++) {
        int t = (y - 110);
        int arch = (t * t) / 90;
        for (i = 0; i < SCREEN_W; i++) {
            int dy = 110 + arch - 86 + ((i - 128) * (i - 128)) / 90 * 0;
            (void)dy;
        }
        (void)arch;
    }
    for (i = 0; i < SCREEN_W; i++) {
        int top = 116 + ((i - 128) * (i - 128)) / 110;
        for (y = top; y < SCREEN_H; y++) {
            uint16_t c = (y - top < 4) ? RGB8(140, 224, 140) : RGB8(96, 196, 104);
            if (((i + y) & 15) == 0) c = RGB8(80, 176, 92);
            gfx_pixel(fb, i, y, c);
        }
    }
    /* trees & pickles row */
    for (i = 0; i < 7; i++) {
        int tx = 14 + i * 38, ty = 118 + ((tx - 128) * (tx - 128)) / 110;
        gfx_fill_rect(fb, tx + 6, ty - 6, 4, 12, RGB8(126, 88, 60));
        gfx_fill_circle(fb, tx + 8, ty - 16, 13, RGB8(58, 148, 82));
        gfx_fill_circle(fb, tx + 2, ty - 12, 8, RGB8(74, 168, 82));
    }
    for (i = 0; i < 8; i++) {
        int c = (i * 2) % CONS_TOTAL;
        int cx = 22 + i * 30, cy = 156 + ((cx - 128) * (cx - 128)) / 300;
        uint16_t col = RGB8(cons_rgb[c][0], cons_rgb[c][1], cons_rgb[c][2]);
        gfx_fill_circle(fb, cx, cy, 11, col);
        gfx_fill_circle(fb, cx, cy, 11, col);
        gfx_jamo_big(fb, cx - 5, cy - 5, c, 1, C_DARK, 0);
    }
    /* logo */
    gfx_fill_round_rect(fb, 22, 16, 212, 62, 10, C_GOLD);
    gfx_fill_round_rect(fb, 23, 17, 210, 60, 9, RGB8(24, 44, 86));
    gfx_text_center(fb, 128, 22, "튀어나와요", C_GOLD, 2);
    gfx_text_center(fb, 128, 44, "피클의 숲 DS", C_WHITE, 2);
    gfx_text_center(fb, 128, 66, "PICKLE FOREST: NEW LEAF DS v1.0.0", RGB8(170, 216, 250), 1);
    gfx_text_center_shadow(fb, 128, 90, "\"우리는 다 만들지 않는다. 우리는 조합한다.\"", C_WHITE, RGB8(30, 60, 110), 1);
    if (g->pet.linked) gfx_text(fb, 6, 104, "트래버 펫 링크 O", RGB8(255, 200, 240), 1);
    if (g->forest.linked) gfx_text(fb, 6, 116, "피클의 숲 링크 O", RGB8(180, 240, 200), 1);
    (void)g;
}

void ui_render_title_bottom(const Game *g, uint16_t *fb)
{
    static const char *const labels[3] = { "새로 시작", "이어하기", "소리 켜짐" };
    int i;
    char buf[64];
    gfx_clear(fb, C_BG);
    gfx_fill_rect(fb, 0, 0, SCREEN_W, 18, C_PANEL2);
    gfx_text_center(fb, 128, 3, "촌장 수첩 — 오늘도 마을에 평화를", C_TEXT, 1);
    for (i = 0; i < 3; i++) {
        int x, y, w, h;
        const char *lab = labels[i];
        title_btn_rect(i, &x, &y, &w, &h);
        if (i == 2) lab = (g->flags & F_SOUND) ? "소리: 켜짐" : "소리: 꺼짐";
        gfx_fill_round_rect(fb, x, y, w, h, 8, g->title_sel == i ? C_GOLD : C_BORDER);
        gfx_fill_round_rect(fb, x + 1, y + 1, w - 2, h - 2, 7, g->title_sel == i ? C_PANEL2 : C_PANEL);
        gfx_text_center(fb, x + w / 2, y + 10, lab, g->title_sel == i ? C_GOLD : C_TEXT, 1);
        if (i == 1 && !g->save_loaded) gfx_text_center(fb, x + w / 2, y + 22, "(저장 없음)", C_DIM, 1);
    }
    str_copy(buf, "도감 36종 · 공공사업 8종 · 컷신 12편");
    gfx_text_center(fb, 128, 170, buf, C_DIM, 1);
    gfx_text_center(fb, 128, 182, "A: 선택  ·  터치 가능", C_DIM, 1);
}

/* ====================================================================== */
/*  dialogue bottom                                                        */
/* ====================================================================== */
void ui_render_dialogue_bottom(const Game *g, uint16_t *fb)
{
    const Dialogue *d = &g->dlg;
    int bx = 4, by, bw = 248, bh, i;
    gfx_clear(fb, C_BG);
    /* faint world-hint background */
    if (d->nchoice > 0) { by = 42; bh = 66; }
    else { by = 102; bh = 86; }
    gfx_fill_round_rect(fb, bx, by, bw, bh, 8, C_GOLD);
    gfx_fill_round_rect(fb, bx + 1, by + 1, bw - 2, bh - 2, 7, C_PANEL);
    if (d->speaker >= 0 && d->speaker < CONS_TOTAL) {
        draw_portrait(fb, d->speaker, d->expr, bx + 6, by + 6);
        gfx_fill_round_rect(fb, bx + 54, by - 6, gfx_text_width(d->name, 1) + 14, 14, 4, C_GOLD);
        gfx_fill_round_rect(fb, bx + 55, by - 5, gfx_text_width(d->name, 1) + 12, 12, 3, C_PANEL2);
        gfx_text(fb, bx + 61, by - 3, d->name, C_GOLD, 1);
        draw_wrapped(fb, bx + 56, by + 12, 184, d->text, d->shown, C_TEXT, 12, 4);
    } else {
        draw_wrapped(fb, bx + 8, by + 8, 232, d->text, d->shown, C_TEXT, 13, 5);
    }
    if (d->nchoice > 0) {
        for (i = 0; i < d->nchoice; i++) {
            int x, y, w, h;
            dlg_button_rect(d->nchoice, i, &x, &y, &w, &h);
            gfx_fill_round_rect(fb, x, y, w, h, 5, d->sel == i ? C_GOLD : C_BORDER);
            gfx_fill_round_rect(fb, x + 1, y + 1, w - 2, h - 2, 4, d->sel == i ? C_PANEL2 : C_PANEL);
            gfx_text(fb, x + 10, y + (h - 10) / 2, d->choice[i], d->sel == i ? C_GOLD : C_TEXT, 1);
            gfx_text(fb, x + w - 12, y + (h - 10) / 2, "▶", C_DIM, 1);
        }
    } else if (d->shown >= d->text_len) {
        if ((d->frames / 20) & 1) gfx_text(fb, bx + bw - 18, by + bh - 14, "▼", C_GOLD, 1);
    }
    if (d->nchoice == 0) gfx_text(fb, 6, 184, "A: 다음  ·  터치", C_DIM, 1);
}

/* ====================================================================== */
/*  cutscene bottom                                                        */
/* ====================================================================== */
void ui_render_cutscene_bottom(const Game *g, uint16_t *fb)
{
    const Cutscene *cs = &g->cs;
    int bx = 4, by = 100, bw = 248, bh = 86, i;
    gfx_clear(fb, RGB8(10, 14, 26));
    /* film strip decor */
    for (i = 0; i < 16; i++) {
        gfx_fill_rect(fb, 8 + i * 15, 6, 9, 10, RGB8(40, 44, 60));
        gfx_fill_rect(fb, 8 + i * 15, 176, 9, 10, RGB8(40, 44, 60));
    }
    gfx_text(fb, 8, 22, cutscene_title(cs->id), C_GOLD, 1);
    if (cs->nchoice > 1 && cs->wait_input) { by = 44; bh = 64; }
    gfx_fill_round_rect(fb, bx, by, bw, bh, 8, C_GOLD);
    gfx_fill_round_rect(fb, bx + 1, by + 1, bw - 2, bh - 2, 7, C_PANEL);
    if (cs->speaker >= 0 && cs->speaker < CONS_TOTAL) {
        draw_portrait(fb, cs->speaker, cs->expr, bx + 6, by + 6);
        gfx_fill_round_rect(fb, bx + 54, by - 6, gfx_text_width(cons_name[cs->speaker], 1) + 14, 14, 4, C_GOLD);
        gfx_fill_round_rect(fb, bx + 55, by - 5, gfx_text_width(cons_name[cs->speaker], 1) + 12, 12, 3, C_PANEL2);
        gfx_text(fb, bx + 61, by - 3, cons_name[cs->speaker], C_GOLD, 1);
        draw_wrapped(fb, bx + 56, by + 12, 184, cs->text ? cs->text : "", cs->shown, C_TEXT, 12, 4);
    } else {
        draw_wrapped(fb, bx + 8, by + 8, 232, cs->text ? cs->text : "", cs->shown, C_TEXT, 13, 5);
    }
    if (cs->nchoice > 1 && cs->wait_input) {
        for (i = 0; i < 2; i++) {
            int x, y, w, h;
            dlg_button_rect(2, i, &x, &y, &w, &h);
            gfx_fill_round_rect(fb, x, y, w, h, 5, cs->sel == i ? C_GOLD : C_BORDER);
            gfx_fill_round_rect(fb, x + 1, y + 1, w - 2, h - 2, 4, cs->sel == i ? C_PANEL2 : C_PANEL);
            gfx_text(fb, x + 10, y + (h - 10) / 2, cs->choice[i] ? cs->choice[i] : "", cs->sel == i ? C_GOLD : C_TEXT, 1);
        }
    } else if (cs->wait_input == 1 && cs->shown >= cs->text_len) {
        if ((cs->frames / 20) & 1) gfx_text(fb, bx + bw - 18, by + bh - 14, "▼", C_GOLD, 1);
    }
    if (!(cs->nchoice > 1 && cs->wait_input)) gfx_text_center(fb, 128, 162, "A: 다음  ·  터치", C_DIM, 1);
}

void ui_render_credits_bottom(const Game *g, uint16_t *fb)
{
    static const char *const lines[] = {
        "튀어나와요 피클의 숲 DS",
        "PICKLE FOREST: NEW LEAF DS v1.0.0",
        "",
        "기획 · 개발 · 디자인",
        "트래버 × 권은우",
        "",
        "\"우리는 다 만들지 않는다. 우리는 조합한다.\"",
        "",
        "한글 폰트: 조합(Johab) 4KB 엔진 (ㅌ 수정)",
        "3D 렌더러: 곡면 지평선 롤링 로그",
        "컷신 엔진: 레터박스 · 카메라 팬 · 선택지",
        "",
        "15 피클",
        "ㄱ 기역이 · ㄴ 니은이 · ㄷ 디귿이",
        "ㄹ 리을이 · ㅁ 미음이 · ㅂ 비읍이",
        "ㅅ 시옷이 · ㅇ 이응이 · ㅈ 지읒이",
        "ㅊ 치읓이 · ㅋ 키읔이 · ㅌ 트래버",
        "ㅍ 피읖이 · ㅎ 히읗이 · ㅃ 빠밤이",
        "",
        "부탁해 주셔서 고마워요, 촌장님!",
        "이제 마을은 영원히 무한 라이프!"
    };
    int n = (int)(sizeof(lines) / sizeof(lines[0]));
    int y0 = 192 - (g->credits_timer / 3) % (n * 12 + 220);
    int i;
    gfx_clear(fb, RGB8(8, 12, 26));
    gfx_fill_rect(fb, 0, 0, SCREEN_W, 3, C_GOLD);
    gfx_fill_rect(fb, 0, SCREEN_H - 3, SCREEN_W, 3, C_GOLD);
    if (g->credits_timer >= CREDITS_LEN) {
        gfx_text_center(fb, 128, 86, "자유 놀이 개방!", C_GOLD, 1);
        gfx_text_center(fb, 128, 102, "A 버튼으로 마을로 돌아가요", C_TEXT, 1);
        return;
    }
    for (i = 0; i < n; i++) {
        int y = y0 + i * 12;
        if (y < 16 || y > 182) continue;
        if (str_len(lines[i]) == 0) continue;
        {
            int w = gfx_text_width(lines[i], 1);
            uint16_t c = (w > 240) ? C_TEXT : ((i == 0 || i == 1) ? C_GOLD : ((i == 4) ? C_PINK : C_TEXT));
            gfx_text_center(fb, 128, y, lines[i], c, 1);
        }
    }
    gfx_fill_rect(fb, 0, 0, SCREEN_W, 14, RGB8(8, 12, 26));
    gfx_fill_rect(fb, 0, 14, SCREEN_W, 1, RGB8(90, 80, 40));
    gfx_text(fb, 6, 9, "A/터치: 빨리 감기", C_GOLD, 1);
}

/* ====================================================================== */
/*  HUD                                                                    */
/* ====================================================================== */
static int mini_house_resident(const Game *g, int slot)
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
static uint16_t mini_color(const Game *g, int zone, int tx, int ty)
{
    char c = (char)map_char(g, zone, tx, ty);
    switch (c) {
        case '~': return RGB8(58, 120, 200);
        case 'b': return RGB8(196, 146, 96);
        case 'B': return pwp_is_built(g, PWP_STONEBRIDGE) ? RGB8(196, 146, 96) : RGB8(58, 120, 200);
        case '=': return RGB8(150, 150, 136);
        case ':': return RGB8(190, 164, 120);
        case 's': return RGB8(140, 104, 76);
        case 'S': return RGB8(236, 220, 160);
        case 'p': return RGB8(206, 160, 110);
        case 'r': return RGB8(90, 80, 80);
        case '#': return RGB8(70, 76, 96);
        case 'T': case 'A': case 'P': case 'O': case 'C': return RGB8(40, 120, 60);
        default: return RGB8(88, 168, 92);
    }
}
static void draw_minimap(const Game *g, uint16_t *fb)
{
    int zone = g->zone, w = zone_w(zone), h = zone_h(zone);
    int ts = 3, mw, mh, ox, oy, x, y, i;
    gfx_fill_round_rect(fb, HUD_MM_X, HUD_MM_Y, HUD_MM_W, HUD_MM_H, 5, C_BORDER);
    gfx_fill_round_rect(fb, HUD_MM_X + 1, HUD_MM_Y + 1, HUD_MM_W - 2, HUD_MM_H - 2, 4, RGB8(14, 22, 40));
    mw = w * ts; mh = h * ts;
    ox = HUD_MM_X + (HUD_MM_W - mw) / 2;
    oy = HUD_MM_Y + 2 + (HUD_MM_H - 4 - mh) / 2;
    for (y = 0; y < h; y++) for (x = 0; x < w; x++) gfx_fill_rect(fb, ox + x * ts, oy + y * ts, ts, ts, mini_color(g, zone, x, y));
    if (zone == ZONE_VILLAGE) {
        for (i = 0; i < struct_count_zone(zone); i++) {
            const StructDef *sd = struct_get(g, zone, i);
            if (!sd) continue;
            if (sd->kind == STR_NPCHOUSE && mini_house_resident(g, sd->arg) < 0) continue;
            gfx_fill_rect(fb, ox + sd->tx * ts, oy + sd->ty * ts, sd->tw * ts, sd->th * ts, RGB8(250, 220, 120));
        }
        for (i = 0; i < PWP_SITE_COUNT; i++) {
            int tx, ty, k;
            pwp_plot_info(i, &tx, &ty, &k);
            gfx_fill_rect(fb, ox + tx * ts, oy + ty * ts, ts + 1, ts + 1, plot_has_built(g, i) ? C_GOLD : RGB8(250, 140, 90));
        }
    } else if (zone == ZONE_MAIN) {
        for (i = 0; i < struct_count_zone(zone); i++) {
            const StructDef *sd = struct_get(g, zone, i);
            if (sd) gfx_fill_rect(fb, ox + sd->tx * ts, oy + sd->ty * ts, sd->tw * ts, sd->th * ts, RGB8(250, 220, 120));
        }
    }
    for (i = 0; i < CONS_TOTAL; i++) {
        int tx, ty;
        if (!npc_active(g, i)) continue;
        if (npc_zone(g, i) != zone) continue;
        npc_tile(g, i, &tx, &ty);
        gfx_fill_rect(fb, ox + tx * ts, oy + ty * ts, 3, 3, RGB8(cons_rgb[i][0], cons_rgb[i][1], cons_rgb[i][2]));
    }
    /* player dot blinks */
    if ((g->frames / 15) & 1) {
        int ptx = g->px >> 4, pty = g->py >> 4;
        gfx_fill_rect(fb, ox + ptx * ts - 1, oy + pty * ts - 1, 4, 4, C_WHITE);
        gfx_fill_rect(fb, ox + ptx * ts, oy + pty * ts, 2, 2, C_RED);
    }
}

static void draw_hud(const Game *g, uint16_t *fb)
{
    char buf[128], lines[4][72];
    int i, phase = day_phase(g->day_time);
    int done, need;

    gfx_clear(fb, C_BG);
    draw_minimap(g, fb);

    /* info box */
    gfx_fill_round_rect(fb, HUD_INFO_X, HUD_INFO_Y, HUD_INFO_W, HUD_INFO_H, 5, C_BORDER);
    gfx_fill_round_rect(fb, HUD_INFO_X + 1, HUD_INFO_Y + 1, HUD_INFO_W - 2, HUD_INFO_H - 2, 4, C_PANEL);
    str_copy(buf, g->zone == ZONE_VILLAGE ? (g->town_name[0] ? g->town_name : "피클의 숲") : (g->zone == ZONE_MAIN ? "상점가" : "420 열대섬"));
    gfx_text(fb, HUD_INFO_X + 5, HUD_INFO_Y + 4, buf, C_GOLD, 1);
    str_copy(buf, time_name(phase)); str_cat(buf, " · "); str_cat(buf, season_name(season_of(g)));
    if (weather_of(g) == 1) str_cat(buf, " · 비"); else if (weather_of(g) == 2) str_cat(buf, " · 눈");
    gfx_text(fb, HUD_INFO_X + 5, HUD_INFO_Y + 15, buf, C_TEXT, 1);
    str_copy(buf, "★"); str_cat_int(buf, stars_of(g)); str_cat(buf, " "); str_cat_int(buf, (int)g->coins); str_cat(buf, "c  메달"); str_cat_int(buf, (int)g->medals);
    gfx_text(fb, HUD_INFO_X + 5, HUD_INFO_Y + 26, buf, C_GOLD, 1);
    if (g->flags & F_BELL_DONE) gfx_text(fb, HUD_INFO_X + 5, HUD_INFO_Y + 37, mayor_title(g), C_PINK, 1);
    else {
        str_copy(buf, "은행 "); str_cat_int(buf, (int)g->bank); str_cat(buf, "c");
        gfx_text(fb, HUD_INFO_X + 5, HUD_INFO_Y + 37, buf, C_DIM, 1);
    }
    {
        char tl[6][72];
        int nl = game_text_wrap(chapter_title(g->chapter), 118, tl, 3);
        for (i = 0; i < nl && i < 2; i++) gfx_text(fb, HUD_INFO_X + 5, HUD_INFO_Y + 49 + i * 12, tl[i], C_GREEN, 1);
        if (nl >= 2) {
            if (g->flags & F_BELL_DONE) {
                str_copy(buf, "은행 "); str_cat_int(buf, (int)g->bank); str_cat(buf, " 메달 "); str_cat_int(buf, (int)g->medals);
                gfx_text(fb, HUD_INFO_X + 5, HUD_INFO_Y + 73, buf, C_DIM, 1);
            } else gfx_text(fb, HUD_INFO_X + 5, HUD_INFO_Y + 73, "L/R:도구 START:수첩", C_DIM, 1);
        } else {
            if (g->flags & F_BELL_DONE) {
                str_copy(buf, "은행 "); str_cat_int(buf, (int)g->bank); str_cat(buf, " · 메달 "); str_cat_int(buf, (int)g->medals);
                gfx_text(fb, HUD_INFO_X + 5, HUD_INFO_Y + 61, buf, C_DIM, 1);
            } else gfx_text(fb, HUD_INFO_X + 5, HUD_INFO_Y + 61, "L/R:도구 START:수첩", C_DIM, 1);
            if (g->pet.linked || g->forest.linked) {
                str_copy(buf, "");
                if (g->pet.linked) str_cat(buf, "펫O ");
                if (g->forest.linked) str_cat(buf, "숲O");
                gfx_text(fb, HUD_INFO_X + 5, HUD_INFO_Y + 73, buf, C_PINK, 1);
            }
        }
    }

    /* objective box */
    gfx_fill_round_rect(fb, HUD_OBJ_X, HUD_OBJ_Y, HUD_OBJ_W, HUD_OBJ_H, 5, C_BORDER);
    gfx_fill_round_rect(fb, HUD_OBJ_X + 1, HUD_OBJ_Y + 1, HUD_OBJ_W - 2, HUD_OBJ_H - 2, 4, C_PANEL);
    gfx_text(fb, HUD_OBJ_X + 5, HUD_OBJ_Y + 3, "오늘의 목표", C_GOLD, 1);
    chapter_goal(g, buf, (int)sizeof(buf), &done, &need);
    {
        int nl = game_text_wrap(buf, 222, lines, 2);
        for (i = 0; i < nl && i < 2; i++) gfx_text(fb, HUD_OBJ_X + 5, HUD_OBJ_Y + 15 + i * 11, lines[i], C_TEXT, 1);
    }
    if (need > 1) {
        int bw = 100, bx = HUD_OBJ_X + HUD_OBJ_W - bw - 6, by = HUD_OBJ_Y + 4;
        if (done > need) done = need;
        gfx_fill_round_rect(fb, bx, by, bw, 8, 4, C_BORDER);
        gfx_fill_round_rect(fb, bx + 1, by + 1, (bw - 2) * done / need, 6, 3, C_GOLD);
    }

    /* tool row */
    for (i = 0; i < TOOL_COUNT; i++) {
        static const char *const tn[4] = { "낚싯대", "잠자리채", "삽", "물뿌리개" };
        int x, y, w, h;
        hud_tool_rect(i, &x, &y, &w, &h);
        gfx_fill_round_rect(fb, x, y, w, h, 4, (g->tool == i) ? C_GOLD : C_BORDER);
        gfx_fill_round_rect(fb, x + 1, y + 1, w - 2, h - 2, 3, (g->tool == i) ? C_PANEL2 : C_PANEL);
        gfx_text_center(fb, x + w / 2, y + 8, tn[i], (g->flags & F_TOOLS) ? ((g->tool == i) ? C_GOLD : C_TEXT) : C_DIM, 1);
    }
    /* buttons */
    {
        static const char *const bn[4] = { "가방", "도감", "수첩", "저장" };
        for (i = 0; i < 4; i++) {
            int x, y, w, h;
            hud_btn_rect(i, &x, &y, &w, &h);
            gfx_fill_round_rect(fb, x, y, w, h, 5, C_BORDER);
            gfx_fill_round_rect(fb, x + 1, y + 1, w - 2, h - 2, 4, C_PANEL2);
            gfx_text_center(fb, x + w / 2, y + 8, bn[i], C_TEXT, 1);
        }
    }
}

/* ====================================================================== */
/*  fishing                                                                */
/* ====================================================================== */
static void draw_fish(const Game *g, uint16_t *fb)
{
    int i;
    gfx_clear(fb, RGB8(16, 44, 84));
    for (i = 0; i < 10; i++) gfx_hline(fb, (i * 37 + g->frames / 3) % 160, (i * 37 + g->frames / 3) % 160 + 90, 20 + i * 16, RGB8(30, 76, 130));
    gfx_fill_rect(fb, 0, 0, SCREEN_W, 22, C_PANEL2);
    gfx_text(fb, 6, 6, g->fish_from_island ? "420 열대섬 바다 낚시" : "강가 낚시", C_TEXT, 1);
    gfx_text(fb, 200, 6, "B: 취소", C_DIM, 1);
    if (g->fish_phase == 0) {
        gfx_text_center(fb, 128, 78, "… 가만히 기다리는 중 …", C_TEXT, 1);
        gfx_fill_circle(fb, 128, 118 + ((g->frames / 20) & 1) * 2, 6, RGB8(240, 90, 90));
        gfx_circle(fb, 128, 118, 14 + (g->frames / 4) % 20, RGB8(110, 180, 240));
    } else if (g->fish_phase == 1) {
        gfx_fill_circle(fb, 128, 96, 34, C_GOLD);
        gfx_fill_circle(fb, 128, 96, 30, RGB8(240, 80, 60));
        gfx_text_center(fb, 128, 88, "!", C_WHITE, 3);
        gfx_text_center(fb, 128, 146, "지금! A 버튼!", C_GOLD, 1);
    } else {
        int bx = 28, bw = 200, by = 96;
        int zx = bx + bw * g->fish_zone / 100, zw = bw * g->fish_zone_w / 100;
        int mx = bx + bw * g->fish_bar / 100;
        gfx_text_center(fb, 128, 56, "초록 칸에 맞춰 A 버튼!", C_TEXT, 1);
        gfx_fill_round_rect(fb, bx - 2, by - 2, bw + 4, 20, 6, C_BORDER);
        gfx_fill_round_rect(fb, bx, by, bw, 16, 5, RGB8(20, 34, 60));
        gfx_fill_round_rect(fb, zx - zw, by, zw * 2, 16, 5, RGB8(90, 210, 120));
        gfx_fill_round_rect(fb, mx - 3, by - 4, 6, 24, 2, C_GOLD);
        gfx_fill_rect(fb, mx - 1, by - 2, 2, 20, C_WHITE);
    }
}

/* ====================================================================== */
/*  bag / dex / note                                                       */
/* ====================================================================== */
static void draw_bag(const Game *g, uint16_t *fb)
{
    char buf[128];
    int i;
    if (g->bag_mode == 1) {
        str_copy(buf, "선물 고르기 → ");
        str_cat(buf, cons_name[nl_clamp(g->gift_cons, 0, CONS_TOTAL - 1)]);
        panel_bg(fb, buf);
    } else panel_bg(fb, "가방 (16칸)");
    for (i = 0; i < BAG_SLOTS; i++) {
        int x, y, w, h;
        bag_slot_rect(i, &x, &y, &w, &h);
        draw_box(fb, x, y, w, h, g->bag_sel == i);
        if (g->bag_id[i] != IT_NONE && g->bag_cnt[i] > 0) {
            char lines[3][72];
            int nl = game_text_wrap(item_name_str(g->bag_id[i]), 52, lines, 2);
            int k;
            for (k = 0; k < nl && k < 2; k++) gfx_text(fb, x + 3, y + 3 + k * 10, lines[k], C_TEXT, 1);
            str_copy(buf, "x"); str_cat_int(buf, g->bag_cnt[i]);
            gfx_text(fb, x + w - gfx_text_width(buf, 1) - 3, y + h - 12, buf, C_GOLD, 1);
        }
    }
    gfx_fill_rect(fb, 0, 174, SCREEN_W, 18, C_PANEL2);
    {
        int item = g->bag_id[g->bag_sel];
        if (item != IT_NONE && g->bag_cnt[g->bag_sel] > 0) {
            str_copy(buf, item_name_str(item));
            str_cat(buf, " · 판매 ");
            str_cat_int(buf, sell_price(g, item));
            str_cat(buf, "코인");
            if (g->bag_mode == 1) str_cat(buf, " · A: 선물!");
            gfx_text(fb, 6, 178, buf, C_TEXT, 1);
        } else gfx_text(fb, 6, 178, g->bag_mode == 1 ? "선물할 아이템을 골라요 (B: 취소)" : "빈 칸", C_DIM, 1);
    }
}

static void draw_dex(const Game *g, uint16_t *fb)
{
    static const char *const tabs[4] = { "물고기", "곤충", "화석", "조합 유물" };
    char buf[128];
    int i;
    panel_bg(fb, "수첩 도감 36종");
    draw_tabs(fb, tabs, 4, g->dex_tab);
    for (i = 0; i < DEX_COUNT; i++) {
        int x, y, w, h;
        int seen = (g->dex_seen & (1ULL << i)) != 0;
        int done = (g->dex_done & (1ULL << i)) != 0;
        dex_cell_rect(i, &x, &y, &w, &h);
        if (i / 12 != g->dex_tab) continue;
        gfx_fill_rect(fb, x, y, w, h - 1, g->dex_sel == i ? C_PANEL2 : C_PANEL);
        if (g->dex_sel == i) gfx_rect(fb, x, y, w, h - 1, C_GOLD);
        if (done) gfx_fill_rect(fb, x + 2, y + 3, 5, 5, C_GOLD);
        else if (seen) gfx_fill_rect(fb, x + 2, y + 3, 5, 5, C_BORDER);
        gfx_text(fb, x + 10, y + 1, seen ? dex_names[i] : "???", done ? C_GOLD : (seen ? C_TEXT : C_DIM), 1);
    }
    gfx_fill_rect(fb, 0, 178, SCREEN_W, 14, C_PANEL2);
    {
        int d = g->dex_sel;
        int seen = (g->dex_seen & (1ULL << d)) != 0;
        int done = (g->dex_done & (1ULL << d)) != 0;
        str_copy(buf, seen ? dex_names[d] : "???");
        str_cat(buf, done ? " — 기증 완료!" : (seen ? " — 발견! 박물관에 기증해요" : " — 아직 발견하지 못했어요"));
        gfx_text(fb, 6, 180, buf, done ? C_GOLD : C_TEXT, 1);
    }
}

static void draw_note(const Game *g, uint16_t *fb)
{
    static const char *const tabs[3] = { "목표", "주민", "마을" };
    char buf[128], lines[8][72];
    int i;
    panel_bg(fb, "촌장 수첩");
    for (i = 0; i < 3; i++) {
        int x, y, w, h;
        note_tab_rect(i, &x, &y, &w, &h);
        gfx_fill_round_rect(fb, x, y, w, h, 3, g->note_page == i ? C_GOLD : C_BORDER);
        gfx_fill_round_rect(fb, x + 1, y + 1, w - 2, h - 2, 2, g->note_page == i ? C_PANEL2 : C_PANEL);
        gfx_text_center(fb, x + w / 2, y + 3, tabs[i], g->note_page == i ? C_GOLD : C_DIM, 1);
    }
    if (g->note_page == 0) {
        int done, need, nl, y = 38;
        gfx_text(fb, 8, y, chapter_title(g->chapter), C_GOLD, 1); y += 14;
        chapter_goal(g, buf, (int)sizeof(buf), &done, &need);
        nl = game_text_wrap(buf, 236, lines, 3);
        for (i = 0; i < nl && i < 3; i++) { gfx_text(fb, 8, y, lines[i], C_TEXT, 1); y += 12; }
        if (need > 1) {
            if (done > need) done = need;
            gfx_fill_round_rect(fb, 8, y + 4, 236, 12, 5, C_BORDER);
            gfx_fill_round_rect(fb, 10, y + 6, 232 * done / need, 8, 4, C_GOLD);
            y += 22;
        }
        y += 2;
        str_copy(buf, "촌장 칭호: "); str_cat(buf, mayor_title(g));
        gfx_text(fb, 8, y, buf, (g->flags & F_BELL_DONE) ? C_PINK : C_DIM, 1); y += 13;
        str_copy(buf, "마을 등급 ★"); str_cat_int(buf, stars_of(g)); str_cat(buf, " (점수 "); str_cat_int(buf, town_score(g)); str_cat(buf, ")");
        gfx_text(fb, 8, y, buf, C_GREEN, 1); y += 14;
        gfx_text(fb, 8, y, "★2 30 · ★3 65 · ★4 105 · ★5 160", C_DIM, 1); y += 14;
        str_copy(buf, "공공사업 "); str_cat_int(buf, (int)((g->pwp_built & 1) + ((g->pwp_built >> 1) & 1) + ((g->pwp_built >> 2) & 1) + ((g->pwp_built >> 3) & 1) + ((g->pwp_built >> 4) & 1) + ((g->pwp_built >> 5) & 1) + ((g->pwp_built >> 6) & 1) + ((g->pwp_built >> 7) & 1)));
        str_cat(buf, "/8 · 꽃 "); str_cat_int(buf, flowers_bloomed(g)); str_cat(buf, "송이");
        gfx_text(fb, 8, y, buf, C_TEXT, 1); y += 14;
        str_copy(buf, "주민 "); str_cat_int(buf, resident_count(g) + 1); str_cat(buf, "명 · 도감 기증 ");
        {
            uint64_t v = g->dex_done; int n = 0;
            while (v) { n += (int)(v & 1ULL); v >>= 1; }
            str_cat_int(buf, n); str_cat(buf, "/36");
        }
        gfx_text(fb, 8, y, buf, C_TEXT, 1);
    } else if (g->note_page == 1) {
        int y = 37;
        for (i = 0; i < CONS_TOTAL && y < 180; i++) {
            int act = npc_active(g, i);
            draw_jamo_badge(fb, i, 16, y + 5, 6);
            str_copy(buf, cons_name[i]);
            str_cat(buf, " ");
            str_cat(buf, act ? cons_role[i] : "아직 이사 전");
            gfx_text(fb, 30, y, buf, act ? C_TEXT : C_DIM, 1);
            if (act) {
                draw_hearts(fb, 196, y, g->friendliness[i]);
                if (g->photo_mask & (1u << i)) gfx_text(fb, 228, y, "사진", C_GOLD, 1);
            }
            y += 10;
        }
    } else {
        int y = 38;
        str_copy(buf, "조례: "); str_cat(buf, ord_names[g->ordinance]);
        gfx_text(fb, 8, y, buf, C_GOLD, 1); y += 13;
        gfx_text(fb, 8, y, ord_desc[g->ordinance], C_DIM, 1); y += 15;
        str_copy(buf, "내 집: "); str_cat(buf, house_name(g->house_level));
        str_cat(buf, " · 마트: ");
        str_cat(buf, g->mart_tier == 1 ? "잡화점" : (g->mart_tier == 2 ? "슈퍼" : "백화점"));
        gfx_text(fb, 8, y, buf, C_TEXT, 1); y += 13;
        str_copy(buf, "꽃밭: "); str_cat_int(buf, flowers_bloomed(g)); str_cat(buf, "/16 · 잡초 "); str_cat_int(buf, g->weed_n);
        gfx_text(fb, 8, y, buf, C_TEXT, 1); y += 13;
        str_copy(buf, "조합 유물: "); str_cat_int(buf, (g->relic_mask & 1) + ((g->relic_mask >> 1) & 1) + ((g->relic_mask >> 2) & 1) + ((g->relic_mask >> 3) & 1)); str_cat(buf, "/4");
        gfx_text(fb, 8, y, buf, C_TEXT, 1); y += 13;
        str_copy(buf, "날짜: "); str_cat_int(buf, (int)g->day + 1); str_cat(buf, "일차 · "); str_cat(buf, season_name(season_of(g)));
        gfx_text(fb, 8, y, buf, C_TEXT, 1); y += 13;
        gfx_text(fb, 8, y, "L/R: 페이지 · B: 닫기", C_DIM, 1);
    }
}

/* ====================================================================== */
/*  shop / museum / pwp / ord / island                                     */
/* ====================================================================== */
static int shop_stock_pub(int tier, int *out)
{
    int n = 0;
    out[n++] = IT_SEED; out[n++] = IT_COOKIE; out[n++] = IT_FURN0; out[n++] = IT_FURN1; out[n++] = IT_FURN2;
    if (tier >= 2) { out[n++] = IT_FURN3; out[n++] = IT_FURN4; out[n++] = IT_FURN5; out[n++] = IT_FURN6; }
    if (tier >= 3) { out[n++] = IT_FURN7; out[n++] = IT_FURN8; out[n++] = IT_FURN9; out[n++] = IT_FURN10; out[n++] = IT_FURN11; }
    return n;
}
static void draw_shop(const Game *g, uint16_t *fb)
{
    static const char *const tabs[3] = { "사기", "팔기", "확장" };
    char buf[128];
    int i, stock[16], ns;
    str_copy(buf, "피클 마트 · ");
    str_cat(buf, g->mart_tier == 1 ? "잡화점" : (g->mart_tier == 2 ? "슈퍼" : "백화점"));
    panel_bg(fb, buf);
    draw_tabs(fb, tabs, 3, g->shop_tab);
    ns = shop_stock_pub(g->mart_tier, stock);
    if (g->shop_tab == 0) {
        int top = list_top(g->shop_sel, ns, 9);
        for (i = 0; i < 9 && top + i < ns; i++) {
            int x, y, w, h, item = stock[top + i], price = buy_price(g, item);
            ui_list_rect(i, &x, &y, &w, &h);
            draw_box(fb, x, y, w, h, g->shop_sel == top + i);
            gfx_text(fb, x + 4, y + 2, item_name_str(item), (int)g->coins >= price ? C_TEXT : C_DIM, 1);
            str_copy(buf, ""); str_cat_int(buf, price); str_cat(buf, "코인");
            gfx_text(fb, x + w - gfx_text_width(buf, 1) - 4, y + 2, buf, C_GOLD, 1);
        }
        gfx_fill_rect(fb, 0, 174, SCREEN_W, 18, C_PANEL2);
        {
            int item = stock[g->shop_sel];
            str_copy(buf, item_name_str(item)); str_cat(buf, " — 부자 마을이면 구매 +20%, 판매 +25%");
            gfx_text(fb, 6, 178, buf, C_DIM, 1);
        }
    } else if (g->shop_tab == 1) {
        int slots[16], n2 = 0, top;
        for (i = 0; i < BAG_SLOTS; i++) if (g->bag_id[i] != IT_NONE && g->bag_cnt[i] > 0) slots[n2++] = i;
        if (n2 == 0) { gfx_text_center(fb, 128, 90, "팔 아이템이 없어요", C_DIM, 1); return; }
        top = list_top(g->shop_sel, n2, 9);
        for (i = 0; i < 9 && top + i < n2; i++) {
            int x, y, w, h, slot = slots[top + i], item = g->bag_id[slot];
            ui_list_rect(i, &x, &y, &w, &h);
            draw_box(fb, x, y, w, h, g->shop_sel == top + i);
            gfx_text(fb, x + 4, y + 2, item_name_str(item), C_TEXT, 1);
            str_copy(buf, "x"); str_cat_int(buf, g->bag_cnt[slot]); str_cat(buf, "  +"); str_cat_int(buf, sell_price(g, item)); str_cat(buf, "코인");
            gfx_text(fb, x + w - gfx_text_width(buf, 1) - 4, y + 2, buf, C_GOLD, 1);
        }
    } else {
        int tier = g->mart_tier;
        gfx_text_center(fb, 128, 54, tier == 1 ? "잡화점 → 슈퍼 확장 (600코인)" : (tier == 2 ? "슈퍼 → 백화점 확장 (1500코인)" : "최고 등급 백화점!"), C_TEXT, 1);
        gfx_text_center(fb, 128, 78, tier == 1 ? "A: 슈퍼로 확장" : (tier == 2 ? "A: 백화점으로 확장" : "더 이상 확장할 수 없어요"), C_GOLD, 1);
        gfx_text_center(fb, 128, 104, "확장하면 새 가구와 상품이 늘어나요", C_DIM, 1);
    }
}
static void draw_museum(const Game *g, uint16_t *fb)
{
    static const char *const tabs[3] = { "기증", "감정", "전시" };
    char buf[128];
    int i, slots[16], ns = 0;
    panel_bg(fb, "박물관 · ㅂ 비읍이");
    draw_tabs(fb, tabs, 3, g->mus_tab);
    if (g->mus_tab == 0 || g->mus_tab == 1) {
        for (i = 0; i < BAG_SLOTS; i++) {
            int item = g->bag_id[i];
            if (item == IT_NONE || g->bag_cnt[i] == 0) continue;
            if (g->mus_tab == 0) {
                int k = item_kind_of(item);
                if ((k == IK_FISH || k == IK_BUG || k == IK_FOSSIL) && item != IT_FOSSIL_RAW) slots[ns++] = i;
            } else if (item == IT_FOSSIL_RAW) slots[ns++] = i;
        }
        if (ns == 0) {
            gfx_text_center(fb, 128, 90, g->mus_tab == 0 ? "기증할 물고기·곤충·화석이 없어요" : "감정할 미감정 화석이 없어요", C_DIM, 1);
            return;
        }
        {
            int sel = g->mus_sel >= ns ? ns - 1 : g->mus_sel;
            int top = list_top(sel, ns, 9);
            for (i = 0; i < 9 && top + i < ns; i++) {
                int x, y, w, h, slot = slots[top + i], item = g->bag_id[slot], d = item_dex_of(item);
                int done = (d >= 0) ? ((g->dex_done & (1ULL << d)) != 0) : 0;
                ui_list_rect(i, &x, &y, &w, &h);
                draw_box(fb, x, y, w, h, sel == top + i);
                gfx_text(fb, x + 4, y + 2, item_name_str(item), done ? C_DIM : C_TEXT, 1);
                gfx_text(fb, x + w - 64, y + 2, done ? "기증완료" : (g->mus_tab == 0 ? "A: 기증" : "A: 감정"), done ? C_DIM : C_GOLD, 1);
            }
        }
    } else {
        uint64_t v = g->dex_done; int n = 0;
        while (v) { n += (int)(v & 1ULL); v >>= 1; }
        str_copy(buf, "도감 기증 "); str_cat_int(buf, n); str_cat(buf, "/36 · 조합 유물 ");
        str_cat_int(buf, (g->relic_mask & 1) + ((g->relic_mask >> 1) & 1) + ((g->relic_mask >> 2) & 1) + ((g->relic_mask >> 3) & 1));
        str_cat(buf, "/4");
        gfx_text_center(fb, 128, 56, buf, C_GOLD, 1);
        if (g->relic_mask == 0x0F && !(g->flags & F_RELIC_SPECIAL) && g->chapter == 8)
            gfx_text_center(fb, 128, 84, "A: 특별 전시 개관!", C_GOLD, 1);
        else gfx_text_center(fb, 128, 84, g->chapter < 8 ? "조합 유물 4종이 모이면 특별 전시가 열려요" : "특별 전시실이 열려 있어요!", C_DIM, 1);
    }
    gfx_fill_rect(fb, 0, 174, SCREEN_W, 18, C_PANEL2);
    gfx_text(fb, 6, 178, g->mus_tab == 0 ? "A: 기증  ·  이미 기증한 것은 표시돼요" : (g->mus_tab == 1 ? "A: 미감정 화석 감정" : "기증현황"), C_DIM, 1);
}
static void draw_pwp(const Game *g, uint16_t *fb)
{
    int kinds[5], n = plot_offers(g->pwp_plot, kinds), i;
    char buf[128];
    panel_bg(fb, g->pwp_plot >= PWP_FREE_PLOTS ? "공공사업 터" : "공공사업 부지");
    for (i = 0; i < n; i++) {
        int x, y, w, h, k = kinds[i], built = pwp_is_built(g, k);
        ui_list_rect(i, &x, &y, &w, &h);
        draw_box(fb, x, y, w, h, g->pwp_sel == i && n > 1);
        gfx_text(fb, x + 4, y + 2, pwp_names[k], built ? C_DIM : C_TEXT, 1);
        str_copy(buf, built ? "완공!" : "");
        if (!built) { str_cat_int(buf, pwp_cost(k)); str_cat(buf, "코인"); }
        gfx_text(fb, x + w - gfx_text_width(buf, 1) - 4, y + 2, buf, built ? C_GREEN : C_GOLD, 1);
    }
    gfx_fill_rect(fb, 0, 150, SCREEN_W, 42, C_PANEL2);
    {
        int k = kinds[nl_clamp(g->pwp_sel, 0, n > 0 ? n - 1 : 0)];
        int nl;
        char lines[3][72];
        str_copy(buf, pwp_desc[k]);
        nl = game_text_wrap(buf, 240, lines, 2);
        for (i = 0; i < nl && i < 2; i++) gfx_text(fb, 6, 154 + i * 12, lines[i], C_TEXT, 1);
        gfx_text(fb, 6, 178, "A: 건설  ·  B: 닫기", C_DIM, 1);
    }
}
static void draw_ord(const Game *g, uint16_t *fb)
{
    int i, sel = nl_clamp(g->ord_sel - 1, 0, 3);
    panel_bg(fb, "마을 조례 (택 1)");
    for (i = 0; i < 4; i++) {
        int x, y, w, h;
        ui_list_rect(i, &x, &y, &w, &h);
        draw_box(fb, x, y, w, h, sel == i);
        gfx_text(fb, x + 4, y + 2, ord_names[i + 1], C_TEXT, 1);
        if (g->ordinance == i + 1) gfx_text(fb, x + w - 40, y + 2, "시행중", C_GREEN, 1);
    }
    gfx_fill_rect(fb, 0, 120, SCREEN_W, 72, C_PANEL2);
    gfx_text(fb, 6, 126, ord_names[sel + 1], C_GOLD, 1);
    draw_wrapped(fb, 6, 140, 240, ord_desc[sel + 1], -1, C_TEXT, 12, 2);
    if (g->ordinance == ORD_NONE) gfx_text(fb, 6, 172, "첫 조례 선포 시 지원금 500코인!", C_GOLD, 1);
    else gfx_text(fb, 6, 172, "A: 이 조례로 변경  ·  B: 닫기", C_DIM, 1);
}
static void draw_island(const Game *g, uint16_t *fb)
{
    static const char *const names[3] = { "달빛 한지 (조합 유물)", "야자열매", "해먹 (가구)" };
    static const int cost[3] = { 2, 1, 4 };
    char buf[128];
    int i;
    panel_bg(fb, "420 열대섬 · 메달 교환소");
    str_copy(buf, "모은 메달: "); str_cat_int(buf, (int)g->medals); str_cat(buf, "개");
    gfx_text(fb, 6, 32, buf, C_GOLD, 1);
    for (i = 0; i < 3; i++) {
        int x, y, w, h;
        ui_list_rect(i, &x, &y, &w, &h);
        draw_box(fb, x, y, w, h, g->isl_sel == i);
        gfx_text(fb, x + 4, y + 2, names[i], C_TEXT, 1);
        str_copy(buf, "메달 "); str_cat_int(buf, cost[i]); str_cat(buf, "개");
        gfx_text(fb, x + w - gfx_text_width(buf, 1) - 4, y + 2, buf, C_GOLD, 1);
    }
    gfx_text(fb, 6, 100, "투어 3종: 제한시간 낚시 · 곤충 잡기 · 숨은 화석 찾기", C_DIM, 1);
    gfx_text(fb, 6, 116, "A: 교환  ·  B: 닫기", C_DIM, 1);
}

/* ====================================================================== */
/*  cafe / clothes / post / house                                          */
/* ====================================================================== */
static void draw_cafe(const Game *g, uint16_t *fb)
{
    static const char *const rows[3] = { "원두", "우유", "설탕" };
    static const char *const opts[3][3] = { { "산미", "고소", "달콤" }, { "없음", "조금", "듬뿍" }, { "없음", "1스푼", "2스푼" } };
    static const char *const hint[3][3] = { { "상큼한 산미", "진한 고소함", "달콤한 향" }, { "우유 없이", "우유 조금", "우유 듬뿍" }, { "설탕 없이", "설탕 한 스푼", "설탕 두 스푼" } };
    char buf[128];
    int r, o, cid = nl_clamp(g->cafe_cust, 0, 2);
    panel_bg(fb, "트래버 카페 · 커피 알바");
    str_copy(buf, "손님 "); str_cat_int(buf, cid + 1); str_cat(buf, "/3 · 서빙 "); str_cat_int(buf, g->cafe_served); str_cat(buf, "잔");
    gfx_text(fb, 6, 19, buf, C_DIM, 1);
    draw_jamo_badge(fb, (cid * 5 + 1) % CONS_TOTAL, 234, 25, 10);
    str_copy(buf, "주문: ");
    str_cat(buf, hint[0][g->cafe_order[0]]); str_cat(buf, " · ");
    str_cat(buf, hint[1][g->cafe_order[1]]); str_cat(buf, " · ");
    str_cat(buf, hint[2][g->cafe_order[2]]);
    draw_wrapped(fb, 6, 33, 224, buf, -1, C_GOLD, 12, 2);
    for (r = 0; r < 3; r++) {
        int ry = 58 + r * 28;
        gfx_text(fb, 8, ry + 6, rows[r], C_TEXT, 1);
        if (g->cafe_row == r) gfx_text(fb, 46, ry + 6, "▶", C_GOLD, 1);
        for (o = 0; o < 3; o++) {
            int x, y, w, h;
            cafe_opt_rect(r, o, &x, &y, &w, &h);
            draw_box(fb, x, y, w, h, g->cafe_pick[r] == o);
            gfx_text_center(fb, x + w / 2, y + 6, opts[r][o], g->cafe_pick[r] == o ? C_GOLD : C_TEXT, 1);
        }
    }
    {
        int x, y, w, h;
        cafe_serve_rect(&x, &y, &w, &h);
        gfx_fill_round_rect(fb, x, y, w, h, 6, g->cafe_row == 3 ? C_GOLD : C_BORDER);
        gfx_fill_round_rect(fb, x + 1, y + 1, w - 2, h - 2, 5, g->cafe_row == 3 ? C_PANEL2 : C_PANEL);
        gfx_text_center(fb, x + w / 2, y + 8, "서빙하기!", g->cafe_row == 3 ? C_GOLD : C_TEXT, 1);
    }
    if (g->cafe_fb_frames > 0 && g->cafe_fb) {
        gfx_text_center(fb, 128, 182, g->cafe_fb == 1 ? "손님이 미소를 지었어요! (+60코인)" : "손님이 고개를 저었어요. 다시 맞춰 봐요!", g->cafe_fb == 1 ? C_GREEN : C_RED, 1);
    } else {
        gfx_text_center(fb, 128, 182, "↑↓ 선택 · ←→ 변경 · A 서빙 · B 나가기", C_DIM, 1);
    }
}
static void draw_clothes(const Game *g, uint16_t *fb)
{
    static const char *const rows[3] = { "모자", "상의", "안경" };
    char buf[128];
    int r, o;
    panel_bg(fb, "멋쟁이 옷가게 · 변신");
    for (r = 0; r < 3; r++) {
        gfx_text(fb, 8, 50 + r * 40, rows[r], C_TEXT, 1);
        if (g->cloth_row == r) gfx_text(fb, 42, 50 + r * 40, "▶", C_GOLD, 1);
        for (o = 0; o < 4; o++) {
            int x, y, w, h;
            uint16_t col;
            cloth_opt_rect(r, o, &x, &y, &w, &h);
            if (r == 0) col = RGB8(hat_rgb[o][0], hat_rgb[o][1], hat_rgb[o][2]);
            else if (r == 1) col = RGB8(shirt_rgb[o][0], shirt_rgb[o][1], shirt_rgb[o][2]);
            else col = o == 0 ? RGB8(90, 100, 120) : RGB8(glasses_rgb[o][0], glasses_rgb[o][1], glasses_rgb[o][2]);
            draw_box(fb, x, y, w, h, g->cloth_row == r && g->cloth_sel == o);
            gfx_fill_round_rect(fb, x + 6, y + 5, w - 12, h - 10, 4, col);
            if (o == 0) gfx_text_center(fb, x + w / 2, y + 12, "없음", C_DARK, 1);
        }
    }
    gfx_fill_rect(fb, 0, 164, SCREEN_W, 28, C_PANEL2);
    {
        int cur = g->cloth_row == 0 ? g->hat : (g->cloth_row == 1 ? g->shirt : g->glasses);
        const char *nm = g->cloth_row == 0 ? hat_names[cur] : (g->cloth_row == 1 ? shirt_names[cur] : glasses_names[cur]);
        str_copy(buf, "선택: "); str_cat(buf, nm); str_cat(buf, " — A: 적용  ·  B: 나가기");
        gfx_text_center(fb, 128, 174, buf, C_TEXT, 1);
    }
}
static void draw_post(const Game *g, uint16_t *fb)
{
    static const char *const tabs[3] = { "편지 쓰기", "편지함", "은행" };
    static const char *const tmpl[3] = { "응원의 편지", "감사의 편지", "초대의 편지" };
    char buf[128];
    int i;
    panel_bg(fb, "우체국 · ㅊ 치읓이");
    draw_tabs(fb, tabs, 3, g->post_tab);
    if (g->post_tab == 0) {
        if (g->post_stage == 0) {
            int list[CONS_TOTAL], ns = 0, top;
            for (i = 0; i < CONS_TOTAL; i++) if (npc_active(g, i) && i != CONS_SSANG) list[ns++] = i;
            {
                int sel = g->post_sel >= ns ? (ns ? ns - 1 : 0) : g->post_sel;
                top = list_top(sel, ns, 9);
                for (i = 0; i < 9 && top + i < ns; i++) {
                    int x, y, w, h;
                    ui_list_rect(i, &x, &y, &w, &h);
                    draw_box(fb, x, y, w, h, sel == top + i);
                draw_jamo_badge(fb, list[top + i], x + 12, y + 7, 5);
                    str_copy(buf, cons_name[list[top + i]]); str_cat(buf, " · "); str_cat(buf, cons_role[list[top + i]]);
                    gfx_text(fb, x + 22, y + 2, buf, C_TEXT, 1);
                }
            }
        } else {
            gfx_text_center(fb, 128, 42, "어떤 마음을 담을까요?", C_GOLD, 1);
            for (i = 0; i < 3; i++) {
                int x, y, w, h;
                ui_list_rect(i, &x, &y, &w, &h);
                draw_box(fb, x, y, w, h, g->post_sel == i);
                gfx_text(fb, x + 6, y + 2, tmpl[i], C_TEXT, 1);
            }
            str_copy(buf, "받는 사람: "); str_cat(buf, cons_name[g->post_rec]);
            gfx_text(fb, 6, 168, buf, C_DIM, 1);
        }
    } else if (g->post_tab == 1) {
        if (g->mail_n == 0) gfx_text_center(fb, 128, 90, "받은 편지가 없어요. 내일 아침 답장이 와요!", C_DIM, 1);
        for (i = 0; i < g->mail_n && i < 9; i++) {
            int x, y, w, h;
            ui_list_rect(i, &x, &y, &w, &h);
            draw_box(fb, x, y, w, h, g->post_sel == i);
            draw_jamo_badge(fb, g->mail[i].cons, x + 12, y + 7, 5);
            str_copy(buf, cons_name[g->mail[i].cons]); str_cat(buf, "의 편지");
            gfx_text(fb, x + 22, y + 2, buf, g->mail[i].read ? C_DIM : C_TEXT, 1);
            gfx_text(fb, x + w - 36, y + 2, g->mail[i].read ? "읽음" : "새 편지", g->mail[i].read ? C_DIM : C_GOLD, 1);
        }
    } else {
        int x, y, w, h;
        str_copy(buf, "지갑: "); str_cat_int(buf, (int)g->coins); str_cat(buf, "코인");
        gfx_text_center(fb, 128, 46, buf, C_GOLD, 1);
        str_copy(buf, "은행: "); str_cat_int(buf, (int)g->bank); str_cat(buf, "코인");
        gfx_text_center(fb, 128, 66, buf, C_GREEN, 1);
        bank_btn_rect(0, &x, &y, &w, &h);
        draw_box(fb, x, y, w, h, 0);
        gfx_text_center(fb, x + w / 2, y + 6, "100 예금", C_TEXT, 1);
        gfx_text_center(fb, x + w / 2, y + 19, "(A)", C_DIM, 1);
        bank_btn_rect(1, &x, &y, &w, &h);
        draw_box(fb, x, y, w, h, 0);
        gfx_text_center(fb, x + w / 2, y + 6, "100 출금", C_TEXT, 1);
        gfx_text_center(fb, x + w / 2, y + 19, "(X)", C_DIM, 1);
        gfx_text_center(fb, 128, 166, "저축은 내일을 든든하게 해요!", C_DIM, 1);
    }
}
static void draw_house(const Game *g, uint16_t *fb)
{
    char buf[128];
    int i;
    str_copy(buf, "내 집 「"); str_cat(buf, house_name(g->house_level)); str_cat(buf, "」 가구 배치");
    panel_bg(fb, buf);
    gfx_fill_round_rect(fb, 8, 20, 240, 130, 6, RGB8(150, 116, 86));
    gfx_fill_round_rect(fb, 12, 24, 232, 122, 4, RGB8(206, 176, 132));
    for (i = 0; i < HOUSE_SLOTS; i++) {
        int x, y, w, h;
        house_slot_rect(i, &x, &y, &w, &h);
        draw_box(fb, x, y, w, h, g->house_sel == i);
        if (g->house_furn[i] != 0xFF) {
            char lines[3][72];
            int item = IT_FURN0 + g->house_furn[i];
            int nl = game_text_wrap(item_name_str(item), 44, lines, 2), k;
            for (k = 0; k < nl && k < 2; k++) gfx_text_center(fb, x + w / 2, y + 8 + k * 10, lines[k], C_TEXT, 1);
            gfx_text(fb, x + 4, y + h - 11, (g->house_rot & (1u << i)) ? "회전↔" : "회전↕", C_GOLD, 1);
        } else gfx_text_center(fb, x + w / 2, y + 18, "빈 칸", C_DIM, 1);
    }
    gfx_fill_rect(fb, 0, 156, SCREEN_W, 36, C_PANEL2);
    gfx_text(fb, 6, 160, "A: 놓기/회전  ·  X: 치우기  ·  B: 나가기", C_TEXT, 1);
    str_copy(buf, "");
    {
        int item = g->bag_id[g->house_sel];
        (void)item;
    }
    gfx_text(fb, 6, 174, "가구는 피클 마트에서 사요 (잡화점→백화점)", C_DIM, 1);
}

/* ====================================================================== */
/*  picker                                                                 */
/* ====================================================================== */
const char *picker_tile_label(int for_kind, int idx)
{
    static const char *const nm[20] = { "가", "나", "다", "라", "마", "바", "사", "아", "자", "차", "카", "타", "파", "하", "은", "우", "민", "서", "준", "별" };
    static const char *const tw[20] = { "피", "클", "의", "숲", "빈칸", "4", "2", "0", "마", "을", "조", "합", "민", "트", "별", "빛", "도", "토", "리", "솔" };
    if (idx < 0 || idx >= 20) return "";
    if (for_kind == 1 || for_kind == 4) return tw[idx];
    return nm[idx];
}
const char *picker_ctrl_label(int idx)
{
    static const char *const c[3] = { "지우기", "완료", "취소" };
    return (idx >= 0 && idx < 3) ? c[idx] : "";
}
static int picker_color_mode(int for_kind) { return for_kind == 2 || for_kind == 5; }

static void draw_picker(const Game *g, uint16_t *fb)
{
    char buf[128];
    int i, is_color = picker_color_mode(g->picker_for);
    int is_name = (g->picker_for == 0 || g->picker_for == 3);
    panel_bg(fb, is_name ? "촌장님의 이름 정하기" : (is_color ? "모자 색 정하기" : "마을 이름 정하기"));
    if (is_color) {
        gfx_text_center(fb, 128, 30, "어떤 색 모자가 어울릴까요?", C_GOLD, 1);
        for (i = 0; i < PC_COUNT; i++) {
            int x, y, w, h;
            picker_color_rect(i, &x, &y, &w, &h);
            gfx_fill_round_rect(fb, x, y, w, h, 8, g->picker_color == i ? C_GOLD : C_BORDER);
            gfx_fill_round_rect(fb, x + 2, y + 2, w - 4, h - 4, 6, RGB8(player_color_rgb_tbl[i][0], player_color_rgb_tbl[i][1], player_color_rgb_tbl[i][2]));
            gfx_text_center(fb, x + w / 2, y + h + 4, player_color_name[i], C_TEXT, 1);
        }
        {
            int x, y, w, h;
            picker_ctrl_rect(1, &x, &y, &w, &h);
            gfx_fill_round_rect(fb, x, y, w, h, 6, C_GOLD);
            gfx_fill_round_rect(fb, x + 1, y + 1, w - 2, h - 2, 5, C_PANEL2);
            gfx_text_center(fb, x + w / 2, y + 8, "완료!", C_GOLD, 1);
        }
        return;
    }
    str_copy(buf, is_name ? "이름: " : "마을 이름: ");
    str_cat(buf, g->picker_buf[0] ? g->picker_buf : "(빈칸)");
    gfx_text_center(fb, 128, 22, buf, C_GOLD, 1);
    for (i = 0; i < 20; i++) {
        int x, y, w, h;
        picker_tile_rect(i, &x, &y, &w, &h);
        draw_box(fb, x, y, w, h, g->picker_sel == i);
        gfx_text_center(fb, x + w / 2, y + 5, picker_tile_label(g->picker_for, i), C_TEXT, 1);
    }
    for (i = 0; i < 3; i++) {
        int x, y, w, h;
        picker_ctrl_rect(i, &x, &y, &w, &h);
        draw_box(fb, x, y, w, h, g->picker_sel == 20 + i);
        gfx_text_center(fb, x + w / 2, y + 8, picker_ctrl_label(i), g->picker_sel == 20 + i ? C_GOLD : C_TEXT, 1);
    }
}

/* ====================================================================== */
/*  bottom dispatcher                                                      */
/* ====================================================================== */
void ui_render_bottom(const Game *g, uint16_t *fb)
{
    if (!g->cs.active || g->bot_mode == BOT_PICKER) {
        switch (g->bot_mode) {
            case BOT_FISH: draw_fish(g, fb); return;
            case BOT_BAG: draw_bag(g, fb); return;
            case BOT_DEX: draw_dex(g, fb); return;
            case BOT_NOTE: draw_note(g, fb); return;
            case BOT_SHOP: draw_shop(g, fb); return;
            case BOT_MUSEUM: draw_museum(g, fb); return;
            case BOT_CAFE: draw_cafe(g, fb); return;
            case BOT_CLOTHES: draw_clothes(g, fb); return;
            case BOT_POST: draw_post(g, fb); return;
            case BOT_PWP: draw_pwp(g, fb); return;
            case BOT_HOUSE: draw_house(g, fb); return;
            case BOT_ISLAND: draw_island(g, fb); return;
            case BOT_ORD: draw_ord(g, fb); return;
            case BOT_PICKER: draw_picker(g, fb); return;
            default: break;
        }
    }
    draw_hud(g, fb);
}

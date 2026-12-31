/*
 * game.h - PICKLE FOREST: NEW LEAF DS+ (튀어나와요 피클의 숲 DS+) v1.1.0
 *
 * A deep ~35 minute Nintendo DS / DSi life-sim RPG inspired by Animal
 * Crossing: New Leaf, starring the 14 Korean-consonant Pickles and the
 * legendary 15th double consonant ㅃ 빠밤이.
 *
 * Pure C99 core (no libnds dependency here): the exact same game.c /
 * cutscene.c / render.c / ui.c compile into the .nds ROM and into the host
 * preview & test harness (tools/preview.c).
 */
#ifndef PICKLE_NEWLEAF_GAME_H
#define PICKLE_NEWLEAF_GAME_H

#include <stdint.h>
#include "gfx.h"

/* ------------------------------------------------------------- keys ---- */
#define GK_A      0x0001
#define GK_B      0x0002
#define GK_SELECT 0x0004
#define GK_START  0x0008
#define GK_RIGHT  0x0010
#define GK_LEFT   0x0020
#define GK_UP     0x0040
#define GK_DOWN   0x0080
#define GK_R      0x0100
#define GK_L      0x0200
#define GK_X      0x0400
#define GK_Y      0x0800

/* ------------------------------------------------------------- world ---- */
#define ZONE_VILLAGE 0
#define ZONE_MAIN    1
#define ZONE_ISLAND  2
#define ZONE_COUNT   3
#define VILLAGE_W 28
#define VILLAGE_H 20
#define MAIN_W    20
#define MAIN_H    10
#define ISLAND_W  16
#define ISLAND_H  14
#define MAP_W_MAX 28
#define MAP_H_MAX 20
#define MAP_PX_W_MAX (MAP_W_MAX * 16)
#define MAP_PX_H_MAX (MAP_H_MAX * 16)
#define TILE_PX 16
#define VIEW_W 256
#define VIEW_H 192

#define PLAYER_SPEED_Q8 320   /* 1.25 px per 60 Hz frame */
#define PLAYER_R 4

/* ------------------------------------------------------- cast & items --- */
#define CONS_COUNT 14          /* ㄱ..ㅎ villagers (bit 0..13) */
#define CONS_TOTAL 15          /* + secret 15th ㅃ 빠밤이 (index 14) */
#define CONS_SSANG 14
#define INITIAL_RESIDENT_MASK ((1u << 1) | (1u << 5) | (1u << 8)) /* ㄴ ㅂ ㅈ : 3 initial residents */

#define BAG_SLOTS 16
#define CAP_ITEMS 99
#define DEX_FISH 12
#define DEX_BUG 12
#define DEX_FOSS 8
#define DEX_RELIC 4
#define DEX_COUNT 36
#define BED_MAX 16             /* garden soil plots */
#define FRUIT_TREE_COUNT 7
#define WEED_MAX 10
#define BUG_MAX 6
#define DIGSPOT_MAX 3
#define HOUSE_SLOTS 8
#define MAIL_MAX 8
#define PWP_FREE_PLOTS 6
#define PWP_COUNT 8
#define PWP_SITE_COUNT 9       /* 6 free plots + 돌다리 + 420 등대 + 황금 종탑 */
#define ORD_COUNT 4
#define FURN_COUNT 12
#define FISH_SPECIES 12
#define BUG_SPECIES 12
#define FOSS_SPECIES 8
#define RELIC_COUNT 4
#define FURN_NAMES 12

/* item ids */
enum {
    IT_NONE = 0,
    /* fish 1..12 (dex 0..11) */
    IT_FISH0 = 1, IT_FISH1, IT_FISH2, IT_FISH3, IT_FISH4, IT_FISH5,
    IT_FISH6, IT_FISH7, IT_FISH8, IT_FISH9, IT_FISH10, IT_FISH11,
    /* bugs 13..24 (dex 12..23) */
    IT_BUG0 = 13, IT_BUG1, IT_BUG2, IT_BUG3, IT_BUG4, IT_BUG5,
    IT_BUG6, IT_BUG7, IT_BUG8, IT_BUG9, IT_BUG10, IT_BUG11,
    IT_FOSSIL_RAW = 25,
    /* fossils 26..33 (dex 24..31) */
    IT_FOSS0 = 26, IT_FOSS1, IT_FOSS2, IT_FOSS3, IT_FOSS4, IT_FOSS5, IT_FOSS6, IT_FOSS7,
    /* relics 34..37 (dex 32..35) */
    IT_RELIC0 = 34, IT_RELIC1, IT_RELIC2, IT_RELIC3,
    /* fruit 38..42 */
    IT_APPLE = 38, IT_PEAR, IT_ORANGE, IT_PEACH, IT_COCONUT,
    IT_SEED,
    IT_FLOWER,
    /* furniture 45..56 */
    IT_FURN0 = 45, IT_FURN1, IT_FURN2, IT_FURN3, IT_FURN4, IT_FURN5,
    IT_FURN6, IT_FURN7, IT_FURN8, IT_FURN9, IT_FURN10, IT_FURN11,
    IT_COOKIE,
    IT_COUNT
};

enum { IK_NONE = 0, IK_FISH, IK_BUG, IK_FOSSIL, IK_RELIC, IK_FRUIT, IK_SEED, IK_FLOWER, IK_FURN, IK_MISC };

/* tools (flags, not bag slots) */
enum { TOOL_ROD = 0, TOOL_NET, TOOL_SHOVEL, TOOL_CAN, TOOL_COUNT };

/* public works projects */
enum {
    PWP_FOUNTAIN = 0, PWP_LAMP, PWP_BENCH, PWP_FLOWERCLOCK, PWP_CAMP,
    PWP_STONEBRIDGE, PWP_LIGHTHOUSE, PWP_BELL, PWP_COUNT_ENUM
};

/* ordinances */
enum { ORD_NONE = 0, ORD_MORNING, ORD_NIGHT, ORD_RICH, ORD_BEAUTY };

/* personalities */
enum { PERS_LIVELY = 0, PERS_CALM, PERS_PLAYFUL, PERS_SCHOLAR, PERS_GLUTTON, PERS_SPORTY };

/* time of day */
#define TIME_MORNING 0
#define TIME_DAY     1
#define TIME_SUNSET  2
#define TIME_NIGHT   3

/* day cycle (frames @60Hz): 4 minutes = 14400 frames */
#define DAY_CYCLE     14400
#define DAY_MORN_END  1200
#define DAY_SUNSET_AT 8400
#define DAY_NIGHT_AT  10800

/* seasons */
#define SEASON_SPRING 0
#define SEASON_SUMMER 1
#define SEASON_AUTUMN 2
#define SEASON_WINTER 3

/* chapters */
#define CHAPTER_MAX 11         /* 1..10 story + 11 free play */
#define CHAPTER_COUNT 11
#define CHAPTER_FREE 11
#define MAX_STARS 5
#define CREDITS_LEN 1400       /* frames of credit roll */

/* story flags */
#define F_SOUND        0x00000001u
#define F_CS02         0x00000002u  /* met ㅇ, accepted the mayor's request */
#define F_TOOLS        0x00000004u  /* received the 4 tools */
#define F_TENT         0x00000008u  /* tent pitched */
#define F_INAUG        0x00000010u  /* inauguration done -> Ch2 */
#define F_CS03         0x00000020u
#define F_GREET3       0x00000040u  /* greeted the 3 initial residents */
#define F_ERRAND3      0x00000080u  /* ㅈ's fish gift errand done */
#define F_ORD_SET      0x00000100u
#define F_CS04         0x00000200u
#define F_MAIN_OPEN    0x00000400u  /* railway signal on */
#define F_CROSS_SEEN   0x00000800u  /* CS05 played */
#define F_SHOP_BOUGHT  0x00001000u
#define F_CLOTHES_CHG  0x00002000u
#define F_PWP_FIRST    0x00004000u
#define F_CAFE_DONE    0x00008000u  /* CS06 played */
#define F_CS07         0x00010000u
#define F_ISLAND_OPEN  0x00020000u  /* CS08 played */
#define F_TOUR_FISH    0x00040000u
#define F_TOUR_BUG     0x00080000u
#define F_TOUR_FOSSIL  0x00100000u
#define F_ISLAND_FISH  0x00200000u  /* caught a rare island fish */
#define F_RELIC_SPECIAL 0x00400000u /* CS09 played */
#define F_SSANG        0x00800000u  /* ㅃ awakened (CS10) */
#define F_BELL_DONE    0x01000000u  /* CS11 played */
#define F_ENDING       0x02000000u  /* CS12 + credits done */
#define F_LETTER_SENT  0x04000000u
#define F_CAMP_INVITED 0x08000000u
#define F_RELIC_TALK   0x10000000u  /* 420 종의 혀 granted */
#define F_SEEN_PETLINK 0x20000000u
#define F_SEEN_FORESTLINK 0x40000000u
#define F_HAS_UPGRADE3 0x80000000u  /* 2층 저택 trophy */

/* ------------------------------------------------------------- save ---- */
#define SAVE_FILE_NAME "pickle_newleaf.sav"
#define SAVE_TMP_NAME  "pickle_newleaf.tmp"
#define SAVE_FILE_SIZE 384
#define SAVE_VERSION   1
#define SAVE_MAGIC0 'P'
#define SAVE_MAGIC1 'K'
#define SAVE_MAGIC2 'N'
#define SAVE_MAGIC3 'L'
#define SAVE_NAME_CAP 24

/* TREVOR PET DS read-only link (trevor_pet.sav, TRVP v3, 336 bytes) */
#define PET_SAVE_FILE_NAME "trevor_pet.sav"
#define PET_SAVE_SIZE      336
#define PET_SAVE_OFF_CRC       8
#define PET_SAVE_OFF_STAGE     16
#define PET_SAVE_OFF_LEVEL     26
#define PET_SAVE_OFF_FORM      180
#define PET_SAVE_OFF_OWNER     322
#define PET_SAVE_OFF_OWNER_SET 326

/* PICKLE FOREST DS read-only link (pickle_forest.sav, PKFR v1 120B / v2 160B) */
#define FOREST_SAVE_FILE_NAME "pickle_forest.sav"
#define FOREST_SAVE_V1_SIZE   120
#define FOREST_SAVE_SIZE      160
#define FOREST_OFF_PNAME      66
#define FOREST_OFF_TNAME      90
#define FOREST_OFF_CHAPTER    26

/* ------------------------------------------------------------ enums ---- */
typedef enum { ST_TITLE = 0, ST_PLAY = 1 } GameState;

typedef enum {
    BOT_HUD = 0,
    BOT_DIALOGUE,
    BOT_FISH,
    BOT_BAG,
    BOT_DEX,
    BOT_NOTE,
    BOT_SHOP,
    BOT_MUSEUM,
    BOT_CAFE,
    BOT_CLOTHES,
    BOT_POST,
    BOT_PWP,
    BOT_HOUSE,
    BOT_ISLAND,
    BOT_PICKER,
    BOT_CREDITS,
    BOT_ORD,
    BOT_COUNT
} BottomMode;

typedef enum {
    CONS_GIYEOK = 0, CONS_NIEUN, CONS_DIGEUT, CONS_RIEUL, CONS_MIEUM,
    CONS_BIEUP, CONS_SIOT, CONS_IEUNG, CONS_JIEUT, CONS_CHIEUT,
    CONS_KIEUK, CONS_TIEUT, CONS_PIEUP, CONS_HIEUH
} ConsId;

typedef enum { PC_YELLOW = 0, PC_MINT, PC_PINK, PC_SKY, PC_COUNT } PlayerColor;

typedef enum {
    T_GRASS = 0, T_MEADOW, T_STONE, T_DIRT, T_WATER, T_BRIDGE, T_SOIL, T_SAND,
    T_PIER, T_RAIL, T_TREE, T_HOUSE, T_KIND_COUNT
} TileKind;

/* structure kinds (3D sprites) */
typedef enum {
    STR_NONE = 0, STR_TOWNHALL, STR_PLAYERHOUSE, STR_NPCHOUSE, STR_MART, STR_MUSEUM,
    STR_CAFE, STR_CLOTHES, STR_POST, STR_BOOTH, STR_STAND, STR_COUNT
} StrKind;

/* structures placed in a zone */
typedef struct {
    uint8_t kind;
    uint8_t tx, ty, tw, th;   /* tile footprint */
    int8_t  arg;              /* npc / motif / slot */
    uint8_t door_tx, door_ty; /* tile in front of the door */
} StructDef;

/* interactables returned by game_get_action() */
enum {
    ACT_NONE = 0, ACT_NPC, ACT_DOOR, ACT_PLOT, ACT_TOUR, ACT_MEDAL, ACT_CAMP,
    ACT_FISH, ACT_DIG, ACT_BUG, ACT_WEED, ACT_SOIL, ACT_FLOWER, ACT_TREE, ACT_WATER,
    ACT_GOTO
};

/* dialogue continuation codes */
typedef enum {
    DLG_NONE = 0,
    DLG_NPC_MENU,      /* arg = cons : 0 이야기 1 선물 2 닫기 */
    DLG_NPC_CHAT,      /* arg = cons */
    DLG_ERRAND_OFFER,  /* arg = cons (ㅈ) : 0 줄게요 1 다음에 */
    DLG_ERRAND_GIVE,   /* arg = cons */
    DLG_HOUSE_MENU,    /* 0 잠자기 1 증축 2 가구 배치 3 닫기 */
    DLG_SLEEP_OK,      /* 0 잠자기 1 취소 */
    DLG_UPGRADE_OK,    /* 0 증축 1 취소 */
    DLG_MAYOR_MENU,    /* 0 조례 1 마을현황 2 공공사업 3 닫기 */
    DLG_CAFE_INTRO,    /* 0 알바 시작 1 나가기 */
    DLG_TOUR_START,    /* arg = tour kind : 0 시작 1 취소 */
    DLG_CAMP_INVITE,   /* arg = cons : 0 영입 1 다음에 */
    DLG_MEDAL_RELIC,   /* arg = item id : 0 교환 1 취소 */
    DLG_TENT_OK,       /* 0 텐트 친다 1 취소 */
    DLG_CS_CONTINUE,   /* cutscene internal */
    DLG_MOVEIN_HELLO,  /* arg = cons: new resident greeting */
    DLG_INAUG_DONE,
    DLG_TOOLS_DONE
} DlgAction;

#define DLG_MAX_CHOICE 4
#define DLG_CHOICE_CAP 32

typedef struct {
    int8_t speaker;                 /* ConsId, or -1 for the narrator */
    int8_t expr;                    /* 0 normal 1 happy 2 surprise 3 sad */
    int8_t nchoice;                 /* 0..3 */
    int8_t action;                  /* DlgAction for a choice page */
    int16_t arg;
    const char *text;
    const char *choice[3];
} ScriptPage;

typedef struct {
    int active;
    int speaker;
    char name[24];
    int expr;
    char text[300];
    int text_len;
    int shown;
    int nchoice;
    char choice[DLG_MAX_CHOICE][DLG_CHOICE_CAP];
    int sel;
    int action;
    int arg;
    const ScriptPage *script;
    int script_len;
    int script_idx;
    int script_end_action;
    int script_end_arg;
    int frames;
} Dialogue;

typedef struct { int x, y, vx, vy, life, col, kind; } Particle;
#define PART_MAX 48

/* --------------------------------------------------------- cutscene ---- */
typedef enum {
    CB_SAY = 0, CB_EXPR, CB_SHOW, CB_HIDE, CB_WALKIN, CB_WALKOUT, CB_CAM, CB_WAIT,
    CB_FADE, CB_FLASH, CB_MOOD, CB_CHOICE, CB_INPUT, CB_SFX, CB_SCENE, CB_BARS,
    CB_SHAKE, CB_HIDEALL, CB_SKIPIF
} CutBeatKind;

typedef struct {
    uint8_t kind;
    int8_t speaker;   /* cons id, -1 narrator */
    int8_t expr;
    int16_t a, b, c;
    const char *text;
    const char *ch0, *ch1;
} CutBeat;

typedef enum {
    SC_TRAIN = 0, SC_STATION, SC_TOWNHALL, SC_PLAZA, SC_MUSEUM, SC_RAIL, SC_CAFE,
    SC_BRIDGE, SC_CAMP, SC_SEA, SC_ISLAND_SHORE, SC_MUSEUM_RELIC, SC_BELLTOWER,
    SC_LIGHTHOUSE, SC_FESTIVAL, SC_STORM, SC_COUNT
} CutSceneId;

typedef enum {
    CL_DAY = 0, CL_MORNING, CL_DUSK, CL_NIGHT, CL_STORM, CL_GOLDEN, CL_DAWN, CL_COUNT
} CutLight;

typedef enum {
    CW_CLEAR = 0, CW_RAIN, CW_SNOW, CW_PETALS, CW_LEAVES, CW_FIREFLIES, CW_SPARKLE, CW_FIREWORKS, CW_COUNT
} CutWeather;

#define CS_COUNT 12
#define CS_MAX_ACTORS 8

typedef struct {
    int active;
    int id;                 /* 1..12 */
    int beat_i;
    int beat_f;
    int speaker;            /* current SAY speaker */
    int expr;
    const char *text;
    int text_len, shown;
    int nchoice;
    const char *choice[2];
    int sel;
    int choice_made;
    int branch;             /* last choice result */
    int fade;               /* 0..16 black overlay */
    int fade_to;
    int fade_frames;
    int flash;
    int shake;
    int scene;
    int light;
    int weather;
    int cam_x, cam_target, cam_speed;
    int bar_h, bar_target;
    int actor_cons[CS_MAX_ACTORS];
    int actor_x[CS_MAX_ACTORS];     /* current animated x (px) */
    int actor_from[CS_MAX_ACTORS];
    int actor_tx[CS_MAX_ACTORS];
    int actor_expr[CS_MAX_ACTORS];
    int actor_vis[CS_MAX_ACTORS];
    int actor_walk_left[CS_MAX_ACTORS];
    int actor_walk_tot[CS_MAX_ACTORS];
    int actor_n;
    int frames;
    int wait_input;         /* SAY / CHOICE waiting for A */
    int wait_frames;        /* timed beat countdown (WAIT / FADE) */
    int input_mode;         /* 0 none, 1 name, 2 town, 3 color */
    int ended;
} Cutscene;

/* ----------------------------------------------------------- structs --- */
typedef struct { int16_t x, y; uint8_t sp; uint8_t alive; uint8_t dir; uint8_t hop; } Bug;
typedef struct { uint8_t tx, ty, on; } TileSpot;
typedef struct { uint8_t cons, tmpl, gift, read; } Mail;

typedef struct {
    int linked; int stage; int level; int secret_form; int owner_set; char owner[24];
} PetLink;

typedef struct {
    int linked; int chapter; int coins; char pname[24]; char tname[24];
} ForestLink;

typedef enum {
    SFX_NONE = 0, SFX_STEP, SFX_TALK, SFX_CHIME, SFX_SPLASH, SFX_CHAPTER, SFX_SAVE,
    SFX_CLICK, SFX_ERROR, SFX_CAST, SFX_BITE, SFX_CATCH, SFX_PLANT, SFX_GATHER,
    SFX_BUY, SFX_FIREWORK, SFX_GOLD, SFX_OPEN, SFX_BELL
} SfxId;

typedef struct {
    /* ---- persistent ---- */
    int px, py;                   /* feet position (world px) */
    uint8_t zone;                 /* ZONE_* */
    uint8_t chapter;              /* 1..10, CHAPTER_FREE */
    uint16_t day;                 /* day counter (season = (day/3)%4) */
    int day_time;                 /* 0..DAY_CYCLE-1 */
    uint32_t coins, bank;
    uint32_t rng;
    uint32_t flags;
    uint8_t pdir;                 /* 0 down 1 up 2 left 3 right */
    uint8_t tool;                 /* selected tool 0..3 */
    uint8_t player_color;
    uint8_t hat, shirt, glasses;  /* 0 none, 1..3 palette */
    uint8_t house_level;          /* 0 tent 1 오두막 2 넓은 집 3 2층 저택 */
    uint8_t mart_tier;            /* 1 잡화점 2 슈퍼 3 백화점 */
    uint8_t ordinance;            /* ORD_* */
    uint16_t resident_mask;       /* 14 bits: moved-in villagers */
    uint16_t recruit_mask;        /* invited through campsite */
    uint8_t friendliness[CONS_TOTAL];
    uint16_t photo_mask;
    uint16_t greet_mask;
    uint16_t met_mask;            /* ever talked */
    uint8_t pwp_built;            /* 8 bits */
    uint8_t plot_pwp[PWP_FREE_PLOTS]; /* PWP kind or 0xFF */
    uint8_t relic_mask;           /* 4 bits in bag? (also kept here) */
    uint64_t dex_seen, dex_done;
    uint16_t medals;
    uint8_t bag_id[BAG_SLOTS], bag_cnt[BAG_SLOTS];
    uint8_t fl_state[BED_MAX], fl_water[BED_MAX], fl_color[BED_MAX];
    uint8_t house_furn[HOUSE_SLOTS], house_rot;
    uint8_t fruit_day[FRUIT_TREE_COUNT]; /* low byte of day when shaken */
    uint8_t ch2_fish, ch2_bug, ch2_fossil, ch2_don_done;
    uint8_t relic_fish_cnt, relic_dig_cnt;
    uint16_t cafe_total;
    uint16_t tours_done_mask;
    uint8_t cs_branch;
    uint8_t mail_n;
    Mail mail[MAIL_MAX];
    uint8_t outbox_cons, outbox_tmpl, letter_pending;
    uint8_t cmail_cons;           /* pending incoming letter from heart-up */
    uint8_t cmail_tmpl, cmail_gift;
    int8_t camp_visitor;          /* cons id or -1 */
    uint8_t camp_day;
    char player_name[SAVE_NAME_CAP];
    char town_name[SAVE_NAME_CAP];
    int save_loaded;

    /* ---- session ---- */
    int state;                    /* GameState */
    int bot_mode;                 /* BottomMode */
    int frames;
    int cam_x_q8;
    int camera_snap;
    int pwalk, pwalk_timer, moving;
    int stepx_acc, stepy_acc;
    int title_sel;
    int chapter_banner_frames;
    char chapter_banner[64];
    char toast[160];
    int toast_frames;
    Dialogue dlg;
    Cutscene cs;

    /* move-in announcements */
    uint8_t movein_q[CONS_TOTAL];
    int movein_n;
    int movein_show_frames;
    int movein_show_cons;
    int movein_total;

    /* picker (name / town / hat color) */
    int picker_for;               /* 0 name 1 town 2 color 3 cs-name 4 cs-town 5 cs-color */
    int picker_sel;
    char picker_buf[SAVE_NAME_CAP];
    int picker_len;
    int picker_color;

    /* fishing */
    int fish_phase;               /* 0 waiting 1 bite 2 bar 3 result */
    int fish_timer, fish_wait, fish_bar, fish_dir, fish_zone, fish_zone_w;
    int fish_result;              /* item id caught */
    int fish_anim;
    int fish_from_island;

    /* tour */
    int tour_kind;                /* -1 none, 0 fish, 1 bug, 2 fossil */
    int tour_frames;
    int tour_catches;

    /* bugs / weeds / dig spots */
    Bug bugs[BUG_MAX];
    int bug_n;
    TileSpot weeds[WEED_MAX];
    int weed_n;
    TileSpot digspots[DIGSPOT_MAX];
    int dig_n;

    /* shops / panels */
    int shop_tab, shop_sel;       /* 0 buy 1 sell 2 expand */
    int mus_tab, mus_sel;
    int cafe_cust, cafe_row, cafe_order[3], cafe_pick[3], cafe_fb, cafe_fb_frames, cafe_served;
    int cloth_sel, cloth_row;
    int post_tab, post_sel, post_stage, post_rec, post_tmpl, mail_sel;
    int pwp_plot, pwp_sel;
    int house_sel, house_mode;
    int isl_sel;
    int bag_sel, bag_mode;        /* 1 = gift mode */
    int dex_tab, dex_sel;
    int note_page, ord_sel;

    /* festival / credits / particles */
    int credits_timer;
    int credit_sel;
    Particle parts[PART_MAX];
    int part_n;

    /* per-day trackers */
    uint16_t talked_today, gift_today;
    int gift_cons;

    /* near action context */
    int act_kind, act_arg, act_wx, act_wy;

    /* save handshake */
    int save_available, save_request, save_dirty, save_manual;
    uint8_t sfx[8];
    int sfx_n;
    int talk_pitch;

    PetLink pet;
    ForestLink forest;
} Game;

typedef struct {
    uint16_t keys_down;
    uint16_t keys_held;
    int touch;
    int touch_down;
    int tx, ty;
} GameInput;

/* ------------------------------------------------------------ layout --- */
#define HUD_MM_X 4
#define HUD_MM_Y 4
#define HUD_MM_W 116
#define HUD_MM_H 82
#define HUD_INFO_X 124
#define HUD_INFO_Y 4
#define HUD_INFO_W 128
#define HUD_INFO_H 82
#define HUD_OBJ_X 4
#define HUD_OBJ_Y 90
#define HUD_OBJ_W 248
#define HUD_OBJ_H 38
#define HUD_TOOL_X 4
#define HUD_TOOL_Y 132
#define HUD_TOOL_W 56
#define HUD_TOOL_H 26
#define HUD_TOOL_GAP 8
#define HUD_BTN_Y 162
#define HUD_BTN_W 58
#define HUD_BTN_H 26
#define HUD_BTN_X0 4
#define HUD_BTN_GAP 5

/* ---------------------------------------------------------- lifecycle -- */
void game_init(Game *g);
void game_set_save_available(Game *g, int ok);
void game_save_done(Game *g, int ok, int manual);
void game_update(Game *g, const GameInput *in);
void game_render_top(const Game *g, uint16_t *fb);
void game_render_bottom(const Game *g, uint16_t *fb);

/* -------------------------------------------------------- flow / story - */
void game_new_game(Game *g);
int  game_continue(Game *g);
int  game_start_cutscene(Game *g, int id);
void game_cutscene_finish(Game *g, int id);
void game_input_done(Game *g, int picker_for);
void game_toast(Game *g, const char *text);
void game_banner(Game *g, const char *text);
void game_sfx(Game *g, int id);
int  day_phase(int t);
const char *time_name(int phase);
int  season_of(const Game *g);
const char *season_name(int s);
int  weather_of(const Game *g);
int  stars_of(const Game *g);
int  town_score(const Game *g);
int  resident_count(const Game *g);
int  npc_active(const Game *g, int cons);
void sync_residents(Game *g);
void check_progress(Game *g);
int  chapter_goal(const Game *g, char *buf, int cap, int *done, int *need);
const char *chapter_title(int ch);
int  flowers_bloomed(const Game *g);
const char *mayor_title(const Game *g);
const char *thanks_line(const Game *g, int cons);

/* dialogue */
void game_start_dialogue(Game *g, int speaker, int expr, const char *text, int action, int arg);
void game_start_script(Game *g, const ScriptPage *pages, int n, int end_action, int end_arg);
void dlg_advance(Game *g);
void dlg_choose(Game *g, int idx);
void dlg_button_rect(int n, int idx, int *x, int *y, int *w, int *h);
void dlg_finish(Game *g, int action, int arg, int choice);
int  game_get_action(const Game *g, int *arg_out);
int  game_action(Game *g);

/* systems (exposed for tests) */
int  bag_add(Game *g, int item, int n);
int  bag_remove(Game *g, int item, int n);
int  bag_count(const Game *g, int item);
int  bag_free_slots(const Game *g);
int  bag_add_first_free(Game *g, int item);
int  bag_take_slot(Game *g, int slot);
int  buy_price(const Game *g, int item);
int  sell_price(const Game *g, int item);
int  item_kind_of(int item);
int  item_dex_of(int item);
int  item_name(int item);
const char *item_name_str(int item);
int  dex_item(int d);
const char *dex_item_name(int d);
int  item_sell(int item);
int  item_price(int item);
int  dex_add(Game *g, int item);
int  donate_item(Game *g, int slot);
int  appraise_fossil(Game *g, int slot);
void do_sleep(Game *g);
void upgrade_house(Game *g);
int  build_pwp(Game *g, int plot, int kind);
int  pwp_cost(int kind);
int  pwp_plot_count(void);
void pwp_plot_info(int plot, int *tx, int *ty, int *kind);
int  plot_offers(int plot, int kinds[5]);
int  plot_has_built(const Game *g, int plot);
int  pwp_is_built(const Game *g, int kind);
void day_spawn_spots(Game *g);
void spawn_bugs(Game *g);
void give_tools(Game *g);
int  catch_fish_result(Game *g);
void start_tour(Game *g, int kind);
void finish_tour(Game *g, int kind);
void start_cafe_session(Game *g);
void cafe_serve(Game *g);
void send_letter(Game *g, int cons, int tmpl);
void deliver_mail(Game *g);
void check_relics(Game *g);
int  resident_photo_gain(Game *g, int cons, int amount);
void player_color_rgb(int color, uint8_t *r, uint8_t *gg, uint8_t *b);
void game_link_pet_info(Game *g, const PetLink *info);
void game_link_forest_info(Game *g, const ForestLink *info);
int  pet_link_parse(const uint8_t *buf, int len, PetLink *out);
int  forest_link_parse(const uint8_t *buf, int len, ForestLink *out);
uint32_t game_crc32(const uint8_t *data, int len);
int  game_export_save(const Game *g, uint8_t *buf, int cap);
int  game_import_save(Game *g, const uint8_t *buf, int len);

/* text helper */
int  game_text_wrap(const char *s, int maxw, char lines[][72], int max_lines);

/* content tables */
extern const char *const cons_glyph[CONS_TOTAL];
extern const uint8_t cons_rgb[CONS_TOTAL][3];
extern const char *const cons_name[CONS_TOTAL];
extern const char *const cons_role[CONS_TOTAL];
extern const uint8_t cons_pers[CONS_TOTAL];
extern const uint8_t cons_fav_kind[CONS_TOTAL];
extern const char *const cons_greet1[CONS_TOTAL];
extern const char *const cons_chat[CONS_TOTAL][4];
extern const char *const player_color_name[PC_COUNT];
extern const uint8_t player_color_rgb_tbl[PC_COUNT][3];
extern const char *const chapter_titles[CHAPTER_COUNT];
extern const char *const ord_names[ORD_COUNT + 1];
extern const char *const ord_desc[ORD_COUNT + 1];
extern const char *const pwp_names[PWP_COUNT];
extern const int pwp_costs[PWP_COUNT];
extern const char *const pwp_desc[PWP_COUNT];
extern const char *const pers_names[6];
extern const char *const hat_names[4];
extern const char *const shirt_names[4];
extern const char *const glasses_names[4];
extern const uint8_t hat_rgb[4][3];
extern const uint8_t shirt_rgb[4][3];
extern const uint8_t glasses_rgb[4][3];
extern const char *const dex_names[DEX_COUNT];
extern const char *const dex_group[4];

/* maps & world helpers */
int  zone_w(int zone);
int  zone_h(int zone);
int  map_char(const Game *g, int zone, int tx, int ty);
int  map_tile_kind(const Game *g, int zone, int tx, int ty);
int  map_walkable(const Game *g, int zone, int tx, int ty);
int  tile_walkable_px(const Game *g, int zone, int px, int py);
void npc_tile(const Game *g, int cons, int *tx, int *ty);
int  npc_zone(const Game *g, int cons);
void npc_world_pos(const Game *g, int cons, int *wx, int *wy);
void door_world_pos(const Game *g, int tx, int ty, int *wx, int *wy);
int  zone_of_plot(int plot, int *tx, int *ty);
int  struct_count_zone(int zone);
const StructDef *struct_get(const Game *g, int zone, int idx);
void flower_screen_pos(int bed, int *wx, int *wy);
int  soil_bed_index(const Game *g, int tx, int ty);
int  fruit_tree_tile(int i, int *tx, int *ty, int *kind);
int  zone_spawn(int zone, int *px, int *py);

/* cutscene (cutscene.c) */
int  cutscene_update(Game *g, const GameInput *in);
void cutscene_begin(Game *g, int id);
const char *cutscene_title(int id);
int  cutscene_exists(int id);
int  cutscene_beat_count(int id, int *has_choice, int *has_input);
void cutscene_skip(Game *g);

/* UI */
void ui_render_title_top(const Game *g, uint16_t *fb);
void render_world_top(const Game *g, uint16_t *fb);
void render_world_hud(const Game *g, uint16_t *fb);  /* transparent HUD pass for the GX 3D top screen */
void render_cutscene_top(const Game *g, uint16_t *fb);
void render_credits_top(const Game *g, uint16_t *fb);
void ui_render_cutscene_bottom(const Game *g, uint16_t *fb);
void ui_render_credits_bottom(const Game *g, uint16_t *fb);
void ui_render_title_bottom(const Game *g, uint16_t *fb);
void ui_render_dialogue_bottom(const Game *g, uint16_t *fb);
void ui_render_bottom(const Game *g, uint16_t *fb);

/* shared rect helpers (renderer + tests) */
void hud_tool_rect(int idx, int *x, int *y, int *w, int *h);
void hud_btn_rect(int idx, int *x, int *y, int *w, int *h);
void title_btn_rect(int idx, int *x, int *y, int *w, int *h);
void bag_slot_rect(int idx, int *x, int *y, int *w, int *h);
void dex_cell_rect(int idx, int *x, int *y, int *w, int *h);
void note_tab_rect(int idx, int *x, int *y, int *w, int *h);
void ui_close_rect(int *x, int *y, int *w, int *h);
void ui_tab_rect(int idx, int *x, int *y, int *w, int *h);
void ui_list_rect(int idx, int *x, int *y, int *w, int *h);
void dex_tab_rect(int idx, int *x, int *y, int *w, int *h);
void cafe_opt_rect(int row, int opt, int *x, int *y, int *w, int *h);
void cafe_serve_rect(int *x, int *y, int *w, int *h);
void cloth_opt_rect(int row, int opt, int *x, int *y, int *w, int *h);
void bank_btn_rect(int idx, int *x, int *y, int *w, int *h);
void house_slot_rect(int idx, int *x, int *y, int *w, int *h);
void picker_tile_rect(int idx, int *x, int *y, int *w, int *h);
void picker_ctrl_rect(int idx, int *x, int *y, int *w, int *h);
void picker_color_rect(int idx, int *x, int *y, int *w, int *h);
const char *picker_tile_label(int for_kind, int idx);
const char *picker_ctrl_label(int idx);
const char *house_name(int level);
int  house_upgrade_cost(int level);
void grant_relic_exchange(Game *g, int idx);
void grant_relic_talk(Game *g);
int  list_top(int sel, int count, int rows);

/* small shared UTF-8 helpers (inline, header-safe) */
static inline int nl_clamp(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
static inline int nl_seq_len(const char *s)
{
    const unsigned char c = (unsigned char)s[0];
    int len, i;
    if (c < 0x80u) return 1;
    if ((c & 0xE0u) == 0xC0u) len = 2;
    else if ((c & 0xF0u) == 0xE0u) len = 3;
    else if ((c & 0xF8u) == 0xF0u) len = 4;
    else return 1;
    for (i = 1; i < len; i++)
        if ((s[i] & 0xC0u) != 0x80u) return 1;
    return len;
}
static inline int nl_cp(const char **pp)
{
    const unsigned char *p = (const unsigned char *)*pp;
    int cp, len;
    if (p[0] < 0x80u) { *pp += 1; return (int)p[0]; }
    if ((p[0] & 0xE0u) == 0xC0u && (p[1] & 0xC0u) == 0x80u) {
        cp = ((p[0] & 0x1Fu) << 6) | (p[1] & 0x3Fu); len = 2;
    } else if ((p[0] & 0xF0u) == 0xE0u && (p[1] & 0xC0u) == 0x80u && (p[2] & 0xC0u) == 0x80u) {
        cp = ((p[0] & 0x0Fu) << 12) | ((p[1] & 0x3Fu) << 6) | (p[2] & 0x3Fu); len = 3;
    } else if ((p[0] & 0xF8u) == 0xF0u && (p[1] & 0xC0u) == 0x80u &&
               (p[2] & 0xC0u) == 0x80u && (p[3] & 0xC0u) == 0x80u) {
        cp = ((p[0] & 0x07u) << 18) | ((p[1] & 0x3Fu) << 12) |
             ((p[2] & 0x3Fu) << 6) | (p[3] & 0x3Fu); len = 4;
    } else { *pp += 1; return '?'; }
    *pp += len;
    return cp;
}
static inline int nl_cp_width(int cp)
{
    if (cp >= 0x20 && cp <= 0x7E) return 6;
    return 11;
}
static inline int nl_utf8_count(const char *s)
{
    int n = 0;
    if (!s) return 0;
    while (*s) { int len = nl_seq_len(s); s += len > 0 ? len : 1; n++; }
    return n;
}

#endif /* PICKLE_NEWLEAF_GAME_H */

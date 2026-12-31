/*
 * world.c - PICKLE FOREST: NEW LEAF DS content tables, maps, world queries
 * and save / cross-game link serialization.
 */
#include <string.h>
#include "game.h"

/* ====================================================================== */
/*  content tables                                                         */
/* ====================================================================== */

const char *const cons_glyph[CONS_TOTAL] = {
    "ㄱ", "ㄴ", "ㄷ", "ㄹ", "ㅁ", "ㅂ", "ㅅ", "ㅇ", "ㅈ", "ㅊ", "ㅋ", "ㅌ", "ㅍ", "ㅎ", "ㅃ"
};
const uint8_t cons_rgb[CONS_TOTAL][3] = {
    { 0xEA, 0x44, 0x36 }, { 0xF0, 0x80, 0x24 }, { 0xF4, 0xE0, 0x30 }, { 0x7A, 0xD6, 0x20 },
    { 0x30, 0xB8, 0xF4 }, { 0x28, 0x78, 0xEE }, { 0xA0, 0x28, 0xF0 }, { 0xD8, 0xA0, 0xF0 },
    { 0xE8, 0x30, 0x78 }, { 0xF4, 0xB0, 0xC8 }, { 0xE8, 0xDE, 0xC0 }, { 0x68, 0xF0, 0xD8 },
    { 0x28, 0xC8, 0x48 }, { 0x98, 0xB8, 0xF4 }, { 0xF8, 0xB0, 0x50 }
};
const char *const cons_name[CONS_TOTAL] = {
    "기역이", "니은이", "디귿이", "리을이", "미음이", "비읍이", "시옷이",
    "이응이", "지읒이", "치읓이", "키읔이", "트래버", "피읖이", "히읗이", "빠밤이"
};
const char *const cons_role[CONS_TOTAL] = {
    "마을 원로", "다정한 이웃", "달리기 이웃", "수다쟁이 이웃", "피클 마트 점원",
    "박물관 관장", "옷가게 주인", "촌장 비서", "장난꾸러기 이웃", "우체국장",
    "마라톤 이웃", "카페 마스터", "뱃사공", "옛 종지기", "15번째 피클"
};
const uint8_t cons_pers[CONS_TOTAL] = {
    PERS_CALM, PERS_LIVELY, PERS_SPORTY, PERS_LIVELY, PERS_GLUTTON, PERS_SCHOLAR,
    PERS_LIVELY, PERS_CALM, PERS_PLAYFUL, PERS_CALM, PERS_SPORTY, PERS_CALM,
    PERS_CALM, PERS_CALM, PERS_LIVELY
};
/* favourite gift item kind per pickle */
const uint8_t cons_fav_kind[CONS_TOTAL] = {
    IK_FISH, IK_FLOWER, IK_FRUIT, IK_BUG, IK_FRUIT, IK_FOSSIL, IK_FURN,
    IK_FLOWER, IK_BUG, IK_FRUIT, IK_FRUIT, IK_MISC, IK_FISH, IK_FLOWER, IK_RELIC
};
const char *const cons_greet1[CONS_TOTAL] = {
    "…흥, 새 촌장이란 게구먼. 나는 마을 원로 기역이일세. 옛날 이야기는 나한테 물어보게.",
    "안녕하세요! 니은이예요. 새 촌장님이라니, 마을에 봄이 왔네요!",
    "안녕하세요! 디귿이요! 매일 아침 강 건너까지 달리기 중이에요!",
    "반가워요! 리을이예요. 이야기꽃 피우는 걸 좋아한답니다!",
    "어서 오세요! 피클 마트의 미음이예요. 맛있는 거 잔뜩 있어요!",
    "반갑습니다, 촌장님. 박물관의 비읍이입니다. 도감 36종을 함께 채워 봐요.",
    "안녕하세요! 멋쟁이 옷가게의 시옷이예요. 오늘 스타일은 어떠세요?",
    "촌장님, 이응이입니다. 무엇이든 도와드릴게요!",
    "히히, 촌장님이구나! 나는 지읒이! 장난의 달인이지!",
    "안녕하세요, 우체국장 치읓이입니다. 편지를 기다리는 마음을 압니다.",
    "안녕! 키읔이야. 오늘도 열 바퀴 달렸어!",
    "어서 오세요, 촌장님. 트래버입니다. 따뜻한 커피 한 잔 드릴까요?",
    "안녕하세요. 뱃사공 피읖이입니다. 달빛 항해는 자신 있지요.",
    "…나는 히읗이다. 옛 종지기였지. 옛날 이야기가 듣고 싶으면 말하게.",
    "안녕! 나는 빠밤이! ㅂ이 두 번 겹쳐서 더 크게 울려!"
};
const char *const cons_chat[CONS_TOTAL][4] = {
    { "종소리 이야기? …내 기억은 419번이야. 더는 말하지 않겠네.", "이 마을에도 법도가 있는 법이지.", "자네, 오래된 것은 함부로 버리는 게 아니야.", "일흔 해를 살아도 종소리는 잊히지 않는 법이지." },
    { "오늘 날씨 참 좋죠? 마을을 한 바퀴 돌아보세요!", "꽃을 심으면 마음도 함께 피어난대요.", "필요한 게 있으면 언제든 말해요!", "촌장님 덕분에 마을이 점점 살아나요!" },
    { "오늘도 한 바퀴 완주! 촌장님도 같이 뛰어요?", "운동 뒤 사과 한 개가 최고죠!", "체력이 곧 마음의 근육이에요!", "강 건너 바람이 참 시원해요!" },
    { "지난밤 별이 쏟아지는 걸 봤어요!", "마을 소문은 저한테 다 있어요!", "촌장님 오늘 옷 멋진데요?", "다음 축제 때 풍선 같이 불어요!" },
    { "신상 과자 들어왔어요. 한 봉지 어떠세요?", "포춘쿠키는 재미로 사는 거예요!", "먹고 나면 힘이 솟아요!", "가게를 확장하면 더 많이 들여올게요!" },
    { "화석은 감정해야 반짝이지요.", "물고기와 곤충은 기증하면 도감에 기록됩니다.", "옛 기록에 420번째 종이 나옵니다. 흥미롭지요?", "조합 유물 4종이 모두 모이면 전설이 깨어납니다." },
    { "모자 하나만 바꿔도 기분이 달라져요!", "안경은 얼굴의 보석이에요!", "촌장님께는 밝은 색이 잘 어울려요.", "다음엔 커플룩도 만들어 볼게요!" },
    { "마을 등급은 공공사업과 꽃, 주민 만족도로 올라가요.", "잊지 마세요. 조례는 사무소에서 언제든 바꿀 수 있어요.", "주민 한 명 한 명이 소중한 마을의 보물이에요!", "오늘 마을도 평화로워요." },
    { "촌장님 모자에 벌레 올라갔다! …농담이에요!", "물고기 한 마리만 있으면 오늘 하루 신나요!", "나중에 큰 종탑에 올라가 볼 거야!", "우리 마을 최고!" },
    { "편지 한 통이 마음의 거리를 좁히지요.", "내일 아침이면 답장이 도착할 거예요.", "저축은 차곡차곡 모으는 재미가 있어요.", "주민에게 편지를 써 보세요." },
    { "달리면 바람이 온몸을 감싸요!", "캠핑장 모닥불에서 스트레칭이 최고!", "촌장님 체력은 괜찮아요?", "아침 달리기는 하루를 바꿔요!" },
    { "커피는 원두와 우유와 설탕의 조합이죠. 조합의 마음이랄까요.", "알바 한 번 해 보실래요? 손님 취향 맞추기!", "한밤의 카페에는 가끔 오래된 손님이 오시지요.", "촌장님의 이야기는 언제나 환영이에요." },
    { "420 열대섬은 밤바다가 금빛으로 빛나요.", "배는 조용히, 파도는 살며시.", "섬 투어에서 메달을 모아 보세요.", "바다 끝에도 420 등대의 불빛이 보일 거예요." },
    { "420번째 종은… 분명 울렸다네.", "기역이 그 친구, 고집은 세도 마음은 따뜻하지.", "종소리가 다시 들리기를, 오늘도 기다리네.", "젊은이, 고개를 들고 지평선을 보게." },
    { "종소리는 마음의 것이라 생각해!", "기역이 아저씨랑 히읗이 아저씨가 화해했어! 최고야!", "열다섯 명이 모이면 무슨 일이든 할 수 있어!", "우리는 다 만들지 않는다. 우리는 조합한다!" }
};

const char *const player_color_name[PC_COUNT] = { "노랑", "민트", "분홍", "하늘" };
const uint8_t player_color_rgb_tbl[PC_COUNT][3] = {
    { 0xFF, 0xD1, 0x4D }, { 0x6F, 0xE8, 0xC4 }, { 0xFF, 0x8F, 0xB8 }, { 0x7E, 0xC8, 0xFF }
};

const char *const chapter_titles[CHAPTER_COUNT] = {
    "제1장 · 밤차와 촌장 취임",
    "제2장 · 첫 번째 마을 일",
    "제3장 · 첫 조례와 주민 인사",
    "제4장 · 철도 너머 상점가",
    "제5장 · 트래버 카페 알바",
    "제6장 · 다리를 건너, ★3 마을",
    "제7장 · 남쪽 420 열대섬 항해",
    "제8장 · 조합 유물의 단서",
    "제9장 · 420 등대와 ★5 도전",
    "제10장 · 피클의 숲 대축제",
    "자유 놀이 · 무한 라이프"
};

const char *const ord_names[ORD_COUNT + 1] = { "없음", "아침형 마을", "밤형 마을", "부자 마을", "아름다운 마을" };
const char *const ord_desc[ORD_COUNT + 1] = {
    "조례가 아직 없어요.",
    "아침 물고기 출현율이 올라가요.",
    "밤 희귀 곤충과 물고기가 잘 나타나요.",
    "판매가 +25%, 구매가 +20%예요.",
    "꽃이 저절로 번식하고 잡초가 사라져요. 호감도 UP!"
};

const char *const pwp_names[PWP_COUNT] = {
    "분수대", "가로등", "나무 벤치", "꽃시계", "캠핑장", "돌다리", "420 등대", "황금 종탑"
};
const int pwp_costs[PWP_COUNT] = { 600, 200, 150, 400, 700, 500, 1500, 2000 };
const char *const pwp_desc[PWP_COUNT] = {
    "광장에 시원한 물보라를 뿌려요.",
    "밤길을 환하게 밝혀요.",
    "쉬어 가기 좋은 나무 벤치예요.",
    "꽃으로 시간을 알려 주는 시계예요.",
    "모닥불과 함께 캠핑 손님이 찾아와요!",
    "강 위에 놓이는 단단한 돌다리예요.",
    "420번째 종소리를 바다로 보내는 등대예요.",
    "15피클이 모이는 황금빛 종탑이에요."
};

const char *const pers_names[6] = { "활발", "차분", "장난", "박학", "먹보", "운동" };
const char *const hat_names[4] = { "민머리", "노란 밀짚모자", "빨간 비니", "파란 캡" };
const char *const shirt_names[4] = { "기본 옷", "초록 셔츠", "분홍 멜빵", "파랑 줄무늬" };
const char *const glasses_names[4] = { "없음", "동그란 안경", "선글라스", "별 안경" };
const uint8_t hat_rgb[4][3] = { { 0xD8, 0xB0, 0x80 }, { 0xFF, 0xD8, 0x5A }, { 0xF0, 0x50, 0x50 }, { 0x40, 0x88, 0xF0 } };
const uint8_t shirt_rgb[4][3] = { { 0xF4, 0xF0, 0xE0 }, { 0x50, 0xC8, 0x70 }, { 0xFF, 0x80, 0xB8 }, { 0x60, 0x90, 0xF0 } };
const uint8_t glasses_rgb[4][3] = { { 0, 0, 0 }, { 0x30, 0x30, 0x40 }, { 0x18, 0x18, 0x20 }, { 0xFF, 0xE0, 0x40 } };

const char *const dex_group[4] = { "물고기", "곤충", "화석", "조합 유물" };
const char *const dex_names[DEX_COUNT] = {
    "붕어", "피라미", "잉어", "금붕어", "메기", "장어", "송사리", "농어", "연어",
    "황금 420 상어", "-2어", "-4어",
    "나비", "노랑나비", "꿀벌", "무당벌레", "매미", "귀뚜라미", "반딧불이", "사마귀",
    "잠자리", "흰나비", "왕사슴벌레", "야자수 딱정벌레",
    "삼엽충 화석", "암모나이트 화석", "공룡 발자국 화석", "나뭇잎 화석", "조개 화석",
    "티라노 뼈 화석", "조합 물고기 화석", "황금 종 화석",
    "조합의 첫 받침", "잃어버린 획 조각", "달빛 한지", "420 종의 혀"
};

/* per-item table (index = item id) */
static const char *const kItemName[IT_COUNT] = {
    "-", /* 0 none */
    "붕어", "피라미", "잉어", "금붕어", "메기", "장어", "송사리", "농어", "연어", "황금 420 상어", "-2어", "-4어",
    "나비", "노랑나비", "꿀벌", "무당벌레", "매미", "귀뚜라미", "반딧불이", "사마귀", "잠자리", "흰나비", "왕사슴벌레", "야자수 딱정벌레",
    "미감정 화석",
    "삼엽충 화석", "암모나이트 화석", "공룡 발자국 화석", "나뭇잎 화석", "조개 화석", "티라노 뼈 화석", "조합 물고기 화석", "황금 종 화석",
    "조합의 첫 받침", "잃어버린 획 조각", "달빛 한지", "420 종의 혀",
    "사과", "배", "오렌지", "복숭아", "야자열매",
    "꽃씨", "꽃",
    "나무 의자", "작은 탁자", "화분", "책장", "촛대", "침대", "텔레비전", "피아노", "420 시계", "조합 액자", "해먹", "별자리 천장등",
    "포춘쿠키"
};
static const uint8_t kItemKind[IT_COUNT] = {
    IK_NONE,
    IK_FISH, IK_FISH, IK_FISH, IK_FISH, IK_FISH, IK_FISH, IK_FISH, IK_FISH, IK_FISH, IK_FISH, IK_FISH, IK_FISH,
    IK_BUG, IK_BUG, IK_BUG, IK_BUG, IK_BUG, IK_BUG, IK_BUG, IK_BUG, IK_BUG, IK_BUG, IK_BUG, IK_BUG,
    IK_FOSSIL,
    IK_FOSSIL, IK_FOSSIL, IK_FOSSIL, IK_FOSSIL, IK_FOSSIL, IK_FOSSIL, IK_FOSSIL, IK_FOSSIL,
    IK_RELIC, IK_RELIC, IK_RELIC, IK_RELIC,
    IK_FRUIT, IK_FRUIT, IK_FRUIT, IK_FRUIT, IK_FRUIT,
    IK_SEED, IK_FLOWER,
    IK_FURN, IK_FURN, IK_FURN, IK_FURN, IK_FURN, IK_FURN, IK_FURN, IK_FURN, IK_FURN, IK_FURN, IK_FURN, IK_FURN,
    IK_MISC
};
static const uint8_t kItemDex[IT_COUNT] = {
    0xFF,
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11,
    12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23,
    0xFF,
    24, 25, 26, 27, 28, 29, 30, 31,
    32, 33, 34, 35,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF
};
static const uint16_t kItemPrice[IT_COUNT] = {
    0,
    300, 180, 360, 420, 520, 700, 150, 600, 800, 3000, 1200, 1500,
    140, 180, 220, 200, 300, 280, 400, 450, 360, 160, 1000, 1200,
    0,
    640, 760, 900, 600, 680, 1600, 1200, 1800,
    0, 0, 0, 0,
    100, 120, 140, 160, 200,
    20, 60,
    150, 200, 120, 400, 180, 500, 600, 900, 700, 650, 550, 800,
    100
};
static const uint16_t kItemSell[IT_COUNT] = {
    0,
    100, 60, 130, 150, 180, 260, 50, 220, 300, 1500, 666, 840,
    60, 80, 100, 90, 140, 130, 200, 220, 170, 70, 500, 600,
    0,
    300, 340, 420, 280, 320, 720, 560, 820,
    0, 0, 0, 0,
    50, 60, 70, 80, 100,
    5, 40,
    75, 100, 60, 200, 90, 250, 300, 450, 350, 325, 275, 400,
    10
};

int item_name(int item) { return (item > 0 && item < IT_COUNT) ? 1 : 0; }
const char *item_name_str(int item) { return (item > 0 && item < IT_COUNT) ? kItemName[item] : "-"; }
int item_kind_of(int item) { return (item > 0 && item < IT_COUNT) ? (int)kItemKind[item] : IK_NONE; }
int item_dex_of(int item) { return (item > 0 && item < IT_COUNT) ? (int)kItemDex[item] : 0xFF; }
int item_sell(int item) { return (item > 0 && item < IT_COUNT) ? (int)kItemSell[item] : 0; }
int item_price(int item) { return (item > 0 && item < IT_COUNT) ? (int)kItemPrice[item] : 0; }
int dex_item(int d) {
    if (d < 0 || d >= DEX_COUNT) return IT_NONE;
    if (d < 12) return IT_FISH0 + d;
    if (d < 24) return IT_BUG0 + (d - 12);
    if (d < 32) return IT_FOSS0 + (d - 24);
    return IT_RELIC0 + (d - 32);
}
const char *dex_item_name(int d) { return (d >= 0 && d < DEX_COUNT) ? dex_names[d] : "-"; }

/* ====================================================================== */
/*  maps                                                                   */
/* ====================================================================== */

static const char *const kMapVillage[VILLAGE_H] = {
    "TTTTTTTTTTTTTrrTTTTTTTTTTTTT",
    "T............::..~~........T",
    "T....##......:.P.~~........T",
    "T....##.A.###:...~~..##....T",
    "T..##.....###:...~~..##....T",
    "T..##....=======.~~..:.....T",
    "T.:::::::=======.~~..:..O..T",
    "T.::.....=======.~~..:.....T",
    "T##:...##=======.~~..:.A...T",
    "T##:...##=======.~~..:.....T",
    "T::::::::....:.::bb:::::::.T",
    "T.:::::::::::::::~~..:...C.T",
    "T.::ssssssss.:...~~..:.....T",
    "T##:ssssssss.:...~~..:.....T",
    "T##:::##:::::::::BB::::::..T",
    "T.::..##.....:...~~..:.....T",
    "T.::::::O....:...~~.P:.....T",
    "T............:...~~........T",
    "SSSSSSSSSSSSSppSS~~SSSSSSSSS",
    "~~~~~~~~~~~~~pp~~~~~~~~~~~~~"
};

static const char *const kMapMain[MAIN_H] = {
    "TTTTTTTTTTTTTTTTTTTT",
    "T..................T",
    "T.###..##..##.##...T",
    "T.###..##..##.##...T",
    "T....==========....T",
    "T....==========....T",
    "T....==###=====....T",
    "T....==###=====....T",
    "T....==========....T",
    "TTTTTTTTTrrTTTTTTTTT"
};

static const char *const kMapIsland[ISLAND_H] = {
    "~~~~~~~~~~~~~~~~",
    "~~~~~~SSSS~~~~~~",
    "~~~~~SSSSSS~~~~~",
    "~~~~SS....SS~~~~",
    "~~~TS#....#ST~~~",
    "~~~SS......SS~~~",
    "~~~S........S~~~",
    "~~~SS......SS~~~",
    "~~~SS#....#SS~~~",
    "~~~TSS....SST~~~",
    "~~~~~TSSSST~~~~~",
    "~~~~~~SppS~~~~~~",
    "~~~~~~~pp~~~~~~~",
    "~~~~~~~pp~~~~~~~"
};

int zone_w(int zone) { return zone == ZONE_MAIN ? MAIN_W : (zone == ZONE_ISLAND ? ISLAND_W : VILLAGE_W); }
int zone_h(int zone) { return zone == ZONE_MAIN ? MAIN_H : (zone == ZONE_ISLAND ? ISLAND_H : VILLAGE_H); }

int map_char(const Game *g, int zone, int tx, int ty)
{
    (void)g;
    if (tx < 0 || ty < 0 || tx >= zone_w(zone) || ty >= zone_h(zone)) return 'T';
    if (zone == ZONE_MAIN) return (unsigned char)kMapMain[ty][tx];
    if (zone == ZONE_ISLAND) return (unsigned char)kMapIsland[ty][tx];
    return (unsigned char)kMapVillage[ty][tx];
}

int map_tile_kind(const Game *g, int zone, int tx, int ty)
{
    char c = (char)map_char(g, zone, tx, ty);
    switch (c) {
        case ',': return T_MEADOW;
        case '=': return T_STONE;
        case ':': return T_DIRT;
        case '~': case 'B': return T_WATER;
        case 'b': return T_BRIDGE;
        case 's': return T_SOIL;
        case 'S': return T_SAND;
        case 'p': return T_PIER;
        case 'r': return T_RAIL;
        case 'T': case 'A': case 'P': case 'O': case 'C': case '#': return T_TREE;
        default: return T_GRASS;
    }
}

int map_walkable(const Game *g, int zone, int tx, int ty)
{
    char c;
    if (tx < 0 || ty < 0 || tx >= zone_w(zone) || ty >= zone_h(zone)) return 0;
    c = (char)map_char(g, zone, tx, ty);
    switch (c) {
        case '.': case ',': case ':': case '=': case 'b': case 's': case 'S': case 'p': case 'r':
            return 1;
        case 'B':
            return pwp_is_built(g, PWP_STONEBRIDGE);
        default:
            return 0;
    }
}

int tile_walkable_px(const Game *g, int zone, int px, int py)
{
    if (px < 4 || py < 4 || px > zone_w(zone) * 16 - 5 || py > zone_h(zone) * 16 - 4) return 0;
    return map_walkable(g, zone, (px - 3) >> 4, (py - 2) >> 4) &&
           map_walkable(g, zone, (px + 3) >> 4, (py - 2) >> 4) &&
           map_walkable(g, zone, (px - 3) >> 4, (py + 2) >> 4) &&
           map_walkable(g, zone, (px + 3) >> 4, (py + 2) >> 4);
}

/* ------------------------------------------------------------ structures - */
static const StructDef kVillageStructs[] = {
    { STR_TOWNHALL,    10,  3, 3, 2, -1, 11,  5 },
    { STR_PLAYERHOUSE,  3,  4, 2, 2,  0,  4,  6 },
    { STR_NPCHOUSE,     1,  8, 2, 2,  0,  2, 10 },
    { STR_NPCHOUSE,     5,  2, 2, 2,  1,  5,  4 },
    { STR_NPCHOUSE,     7,  8, 2, 2,  2,  7, 10 },
    { STR_NPCHOUSE,     1, 13, 2, 2,  3,  2, 15 },
    { STR_NPCHOUSE,     6, 14, 2, 2,  4,  6, 16 },
    { STR_NPCHOUSE,    21,  3, 2, 2,  5, 21,  5 }
};
static const StructDef kMainStructs[] = {
    { STR_MART,     2, 2, 3, 2, 0,  3, 4 },
    { STR_CLOTHES,  7, 2, 2, 2, 0,  7, 4 },
    { STR_CAFE,    11, 2, 2, 2, 0, 11, 4 },
    { STR_POST,    14, 2, 2, 2, 0, 14, 4 },
    { STR_MUSEUM,   7, 6, 3, 2, 0,  8, 8 }
};
static const StructDef kIslandStructs[] = {
    { STR_BOOTH,  5, 4, 1, 1, 0,  5, 4 },
    { STR_BOOTH, 10, 4, 1, 1, 1, 10, 4 },
    { STR_BOOTH,  5, 8, 1, 1, 2,  5, 8 },
    { STR_STAND, 10, 8, 1, 1, 3, 10, 8 }
};
int struct_count_zone(int zone)
{
    if (zone == ZONE_MAIN) return (int)(sizeof(kMainStructs) / sizeof(kMainStructs[0]));
    if (zone == ZONE_ISLAND) return (int)(sizeof(kIslandStructs) / sizeof(kIslandStructs[0]));
    return (int)(sizeof(kVillageStructs) / sizeof(kVillageStructs[0]));
}
const StructDef *struct_get(const Game *g, int zone, int idx)
{
    (void)g;
    if (idx < 0 || idx >= struct_count_zone(zone)) return 0;
    if (zone == ZONE_MAIN) return &kMainStructs[idx];
    if (zone == ZONE_ISLAND) return &kIslandStructs[idx];
    return &kVillageStructs[idx];
}

/* --------------------------------------------------------------- NPCs ---- */
int npc_zone(const Game *g, int cons)
{
    switch (cons) {
        case CONS_MIEUM: case CONS_SIOT: case CONS_CHIEUT: case CONS_TIEUT:
            return ZONE_MAIN;
        case CONS_BIEUP:
            return (g->flags & F_MAIN_OPEN) ? ZONE_MAIN : ZONE_VILLAGE;
        default:
            return ZONE_VILLAGE;
    }
}

void npc_tile(const Game *g, int cons, int *tx, int *ty)
{
    int x = 0, y = 0;
    switch (cons) {
        case CONS_GIYEOK: x = 9; y = 7; break;
        case CONS_NIEUN:  x = 3; y = 10; break;
        case CONS_DIGEUT: x = 22; y = 7; break;
        case CONS_RIEUL:  x = 13; y = 11; break;
        case CONS_MIEUM:  x = 4; y = 4; break;
        case CONS_BIEUP:
            if (g->flags & F_MAIN_OPEN) { x = 8; y = 8; } else { x = 14; y = 7; }
            break;
        case CONS_SIOT:   x = 8; y = 5; break;
        case CONS_IEUNG:  x = 11; y = 6; break;
        case CONS_JIEUT:  x = 5; y = 5; break;
        case CONS_CHIEUT: x = 15; y = 5; break;
        case CONS_KIEUK:  x = 15; y = 7; break;
        case CONS_TIEUT:  x = 12; y = 5; break;
        case CONS_PIEUP:  x = 12; y = 17; break;
        case CONS_HIEUH:  x = 22; y = 5; break;
        case CONS_SSANG:  x = 12; y = 8; break;
        default: break;
    }
    if (tx) *tx = x;
    if (ty) *ty = y;
}

void npc_world_pos(const Game *g, int cons, int *wx, int *wy)
{
    int tx, ty;
    npc_tile(g, cons, &tx, &ty);
    if (wx) *wx = tx * 16 + 8;
    if (wy) *wy = ty * 16 + 12;
}

void door_world_pos(const Game *g, int tx, int ty, int *wx, int *wy)
{
    (void)g;
    if (wx) *wx = tx * 16 + 8;
    if (wy) *wy = ty * 16 + 12;
}

/* ----------------------------------------------------------- PWP plots --- */
/* plots 0..5 free plots, 6 stone bridge, 7 420 lighthouse, 8 golden bell */
static const uint8_t kPlotTile[PWP_SITE_COUNT][2] = {
    { 5, 7 }, { 15, 12 }, { 20, 8 }, { 24, 9 }, { 22, 13 }, { 12, 16 },
    { 17, 14 }, { 24, 17 }, { 23, 3 }
};
int pwp_plot_count(void) { return PWP_SITE_COUNT; }
void pwp_plot_info(int plot, int *tx, int *ty, int *kind)
{
    if (plot < 0 || plot >= PWP_SITE_COUNT) { if (tx) *tx = 0; if (ty) *ty = 0; if (kind) *kind = -1; return; }
    if (tx) *tx = kPlotTile[plot][0];
    if (ty) *ty = kPlotTile[plot][1];
    if (kind) *kind = (plot == 6) ? PWP_STONEBRIDGE : (plot == 7 ? PWP_LIGHTHOUSE : (plot == 8 ? PWP_BELL : -1));
}
int zone_of_plot(int plot, int *tx, int *ty)
{
    int kind;
    pwp_plot_info(plot, tx, ty, &kind);
    return ZONE_VILLAGE;
}

/* ------------------------------------------------------------- soil ------ */
int soil_bed_index(const Game *g, int tx, int ty)
{
    (void)g;
    if (tx < 4 || tx > 11 || ty < 12 || ty > 13) return -1;
    return (ty - 12) * 8 + (tx - 4);
}
void flower_screen_pos(int bed, int *wx, int *wy)
{
    int tx = 4 + (bed % 8), ty = 12 + (bed / 8);
    if (wx) *wx = tx * 16 + 8;
    if (wy) *wy = ty * 16 + 10;
}

/* --------------------------------------------------------- fruit trees -- */
static const uint8_t kFruitTree[FRUIT_TREE_COUNT][3] = {
    { 8, 3, IT_APPLE }, { 15, 2, IT_PEAR }, { 24, 6, IT_ORANGE }, { 25, 11, IT_PEACH },
    { 23, 8, IT_APPLE }, { 20, 16, IT_PEAR }, { 8, 16, IT_ORANGE }
};
int fruit_tree_tile(int i, int *tx, int *ty, int *kind)
{
    if (i < 0 || i >= FRUIT_TREE_COUNT) return 0;
    if (tx) *tx = kFruitTree[i][0];
    if (ty) *ty = kFruitTree[i][1];
    if (kind) *kind = kFruitTree[i][2];
    return 1;
}

int zone_spawn(int zone, int *px, int *py)
{
    int x = 13, y = 1;
    if (zone == ZONE_MAIN) { x = 9; y = 8; }
    else if (zone == ZONE_ISLAND) { x = 7; y = 11; }
    if (px) *px = x * 16 + 8;
    if (py) *py = y * 16 + 12;
    return 1;
}

/* ====================================================================== */
/*  text wrap (code point based)                                           */
/* ====================================================================== */
int game_text_wrap(const char *s, int maxw, char lines[][72], int max_lines)
{
    int total = 0;
    const char *p = s ? s : "";
    if (!p[0]) return 0;
    while (*p) {
        char cur[72];
        int cl = 0, w = 0;
        cur[0] = 0;
        while (*p == ' ') p++;
        if (!*p) break;
        while (*p) {
            const char *q = p;
            int cp = nl_cp(&q);
            int cw = nl_cp_width(cp);
            int len = (int)(q - p);
            if (cp == '\n') { p = q; break; }
            if (cl > 0 && w + cw > maxw) break;
            if (cl + len >= 71) break;
            memcpy(cur + cl, p, (size_t)len);
            cl += len;
            w += cw;
            p = q;
        }
        cur[cl] = 0;
        /* strip trailing spaces */
        while (cl > 0 && cur[cl - 1] == ' ') cur[--cl] = 0;
        if (cl > 0) {
            if (total < max_lines && lines) memcpy(lines[total], cur, (size_t)cl + 1);
            total++;
        }
    }
    return total;
}

/* ====================================================================== */
/*  save / load                                                            */
/* ====================================================================== */
static uint16_t get16(const uint8_t *p) { return (uint16_t)(p[0] | ((uint16_t)p[1] << 8)); }
static void put16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)(v & 0xFF); p[1] = (uint8_t)(v >> 8); }
static uint32_t get32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static void put32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFF); p[1] = (uint8_t)((v >> 8) & 0xFF);
    p[2] = (uint8_t)((v >> 16) & 0xFF); p[3] = (uint8_t)((v >> 24) & 0xFF);
}

uint32_t game_crc32(const uint8_t *data, int len)
{
    uint32_t crc = 0xFFFFFFFFu;
    int i, k;
    if (!data) return 0;
    for (i = 0; i < len; i++) {
        crc ^= (uint32_t)data[i];
        for (k = 0; k < 8; k++)
            crc = (crc & 1u) ? ((crc >> 1) ^ 0xEDB88320u) : (crc >> 1);
    }
    return crc ^ 0xFFFFFFFFu;
}

int game_export_save(const Game *g, uint8_t *buf, int cap)
{
    int o, i;
    if (!g || !buf || cap < SAVE_FILE_SIZE) return 0;
    memset(buf, 0, (size_t)SAVE_FILE_SIZE);
    buf[0] = SAVE_MAGIC0; buf[1] = SAVE_MAGIC1; buf[2] = SAVE_MAGIC2; buf[3] = SAVE_MAGIC3;
    put16(buf + 4, SAVE_VERSION);
    put16(buf + 6, SAVE_FILE_SIZE);
    o = 12;
    put16(buf + o, (uint16_t)nl_clamp(g->px, 0, MAP_PX_W_MAX - 1)); o += 2;
    put16(buf + o, (uint16_t)nl_clamp(g->py, 0, MAP_PX_H_MAX - 1)); o += 2;
    buf[o++] = g->zone;
    buf[o++] = g->chapter;
    put16(buf + o, g->day); o += 2;
    put16(buf + o, (uint16_t)nl_clamp(g->day_time, 0, DAY_CYCLE - 1)); o += 2;
    put32(buf + o, g->coins); o += 4;
    put32(buf + o, g->bank); o += 4;
    put32(buf + o, g->rng); o += 4;
    put32(buf + o, g->flags); o += 4;
    buf[o++] = g->pdir;
    buf[o++] = g->tool;
    buf[o++] = g->player_color;
    buf[o++] = g->hat;
    buf[o++] = g->shirt;
    buf[o++] = g->glasses;
    buf[o++] = g->house_level;
    buf[o++] = g->mart_tier;
    buf[o++] = g->ordinance;
    put16(buf + o, g->resident_mask); o += 2;
    put16(buf + o, g->recruit_mask); o += 2;
    for (i = 0; i < CONS_TOTAL; i++) buf[o++] = (uint8_t)nl_clamp(g->friendliness[i], 0, 5);
    put16(buf + o, g->photo_mask); o += 2;
    put16(buf + o, g->greet_mask); o += 2;
    put16(buf + o, g->met_mask); o += 2;
    buf[o++] = g->pwp_built;
    for (i = 0; i < PWP_FREE_PLOTS; i++) buf[o++] = g->plot_pwp[i];
    buf[o++] = g->relic_mask;
    put32(buf + o, (uint32_t)(g->dex_seen & 0xFFFFFFFFu)); o += 4;
    put32(buf + o, (uint32_t)(g->dex_seen >> 32)); o += 4;
    put32(buf + o, (uint32_t)(g->dex_done & 0xFFFFFFFFu)); o += 4;
    put32(buf + o, (uint32_t)(g->dex_done >> 32)); o += 4;
    put16(buf + o, g->medals); o += 2;
    for (i = 0; i < BAG_SLOTS; i++) buf[o++] = g->bag_id[i];
    for (i = 0; i < BAG_SLOTS; i++) buf[o++] = g->bag_cnt[i];
    for (i = 0; i < BED_MAX; i++) buf[o++] = g->fl_state[i];
    for (i = 0; i < BED_MAX; i++) buf[o++] = g->fl_water[i];
    for (i = 0; i < BED_MAX; i++) buf[o++] = g->fl_color[i];
    for (i = 0; i < HOUSE_SLOTS; i++) buf[o++] = g->house_furn[i];
    buf[o++] = g->house_rot;
    for (i = 0; i < FRUIT_TREE_COUNT; i++) buf[o++] = g->fruit_day[i];
    buf[o++] = g->ch2_fish; buf[o++] = g->ch2_bug; buf[o++] = g->ch2_fossil; buf[o++] = g->ch2_don_done;
    buf[o++] = g->relic_fish_cnt; buf[o++] = g->relic_dig_cnt;
    put16(buf + o, g->cafe_total); o += 2;
    put16(buf + o, g->tours_done_mask); o += 2;
    buf[o++] = g->cs_branch;
    buf[o++] = g->mail_n;
    for (i = 0; i < MAIL_MAX; i++) {
        buf[o++] = g->mail[i].cons; buf[o++] = g->mail[i].tmpl;
        buf[o++] = g->mail[i].gift; buf[o++] = g->mail[i].read;
    }
    buf[o++] = g->outbox_cons; buf[o++] = g->outbox_tmpl; buf[o++] = g->letter_pending;
    buf[o++] = g->cmail_cons; buf[o++] = g->cmail_tmpl; buf[o++] = g->cmail_gift;
    buf[o++] = (uint8_t)(g->camp_visitor < 0 ? 0xFF : g->camp_visitor); buf[o++] = g->camp_day;
    for (i = 0; i < SAVE_NAME_CAP; i++) buf[o++] = (uint8_t)(i < (int)sizeof(g->player_name) ? g->player_name[i] : 0);
    for (i = 0; i < SAVE_NAME_CAP; i++) buf[o++] = (uint8_t)(i < (int)sizeof(g->town_name) ? g->town_name[i] : 0);
    if (o > SAVE_FILE_SIZE - 4) return 0;
    put32(buf + 8, game_crc32(buf + 12, SAVE_FILE_SIZE - 12));
    return SAVE_FILE_SIZE;
}

int game_import_save(Game *g, const uint8_t *buf, int len)
{
    int o, i;
    if (!g || !buf) return 0;
    if (len != SAVE_FILE_SIZE) return 0;
    if (buf[0] != SAVE_MAGIC0 || buf[1] != SAVE_MAGIC1 || buf[2] != SAVE_MAGIC2 || buf[3] != SAVE_MAGIC3) return 0;
    if (get16(buf + 4) != SAVE_VERSION || get16(buf + 6) != SAVE_FILE_SIZE) return 0;
    if (get32(buf + 8) != game_crc32(buf + 12, SAVE_FILE_SIZE - 12)) return 0;

    o = 12;
    g->px = get16(buf + o); o += 2;
    g->py = get16(buf + o); o += 2;
    g->zone = buf[o++]; if (g->zone >= ZONE_COUNT) return 0;
    g->chapter = buf[o++]; if (g->chapter < 1 || g->chapter > CHAPTER_MAX) return 0;
    g->day = get16(buf + o); o += 2;
    g->day_time = get16(buf + o); o += 2;
    if (g->day_time >= DAY_CYCLE) g->day_time = 0;
    g->coins = get32(buf + o); o += 4;
    g->bank = get32(buf + o); o += 4;
    g->rng = get32(buf + o); o += 4;
    g->flags = get32(buf + o); o += 4;
    g->pdir = (uint8_t)(buf[o++] & 3);
    g->tool = (uint8_t)(buf[o++] % TOOL_COUNT);
    g->player_color = (uint8_t)(buf[o++] % PC_COUNT);
    g->hat = (uint8_t)(buf[o++] & 3);
    g->shirt = (uint8_t)(buf[o++] & 3);
    g->glasses = (uint8_t)(buf[o++] & 3);
    g->house_level = (uint8_t)(buf[o++] % 4);
    g->mart_tier = (uint8_t)buf[o++]; if (g->mart_tier < 1 || g->mart_tier > 3) g->mart_tier = 1;
    g->ordinance = (uint8_t)(buf[o++] % (ORD_COUNT + 1));
    g->resident_mask = get16(buf + o); o += 2;
    g->recruit_mask = get16(buf + o); o += 2;
    for (i = 0; i < CONS_TOTAL; i++) g->friendliness[i] = (uint8_t)(buf[o++] > 5 ? 5 : buf[o - 1]);
    g->photo_mask = get16(buf + o); o += 2;
    g->greet_mask = get16(buf + o); o += 2;
    g->met_mask = get16(buf + o); o += 2;
    g->pwp_built = buf[o++];
    for (i = 0; i < PWP_FREE_PLOTS; i++) {
        uint8_t v = buf[o++];
        g->plot_pwp[i] = (v == 0xFF || v >= PWP_COUNT) ? 0xFF : v;
    }
    g->relic_mask = (uint8_t)(buf[o++] & 0x0F);
    g->dex_seen = (uint64_t)get32(buf + o) | ((uint64_t)get32(buf + o + 4) << 32); o += 8;
    g->dex_done = (uint64_t)get32(buf + o) | ((uint64_t)get32(buf + o + 4) << 32); o += 8;
    g->dex_seen &= ((1ULL << DEX_COUNT) - 1ULL);
    g->dex_done &= ((1ULL << DEX_COUNT) - 1ULL);
    g->medals = get16(buf + o); o += 2;
    for (i = 0; i < BAG_SLOTS; i++) g->bag_id[i] = buf[o++];
    for (i = 0; i < BAG_SLOTS; i++) g->bag_cnt[i] = buf[o++];
    for (i = 0; i < BAG_SLOTS; i++) {
        if (g->bag_id[i] >= IT_COUNT) { g->bag_id[i] = IT_NONE; g->bag_cnt[i] = 0; }
    }
    for (i = 0; i < BED_MAX; i++) g->fl_state[i] = (uint8_t)(buf[o++] % 4);
    for (i = 0; i < BED_MAX; i++) g->fl_water[i] = (uint8_t)(buf[o++] & 1);
    for (i = 0; i < BED_MAX; i++) g->fl_color[i] = (uint8_t)(buf[o++] & 3);
    for (i = 0; i < HOUSE_SLOTS; i++) {
        uint8_t v = buf[o++];
        g->house_furn[i] = (v == 0xFF || v >= FURN_COUNT) ? 0xFF : v;
    }
    g->house_rot = buf[o++];
    for (i = 0; i < FRUIT_TREE_COUNT; i++) g->fruit_day[i] = buf[o++];
    g->ch2_fish = buf[o++]; g->ch2_bug = buf[o++]; g->ch2_fossil = buf[o++]; g->ch2_don_done = buf[o++];
    g->relic_fish_cnt = buf[o++]; g->relic_dig_cnt = buf[o++];
    g->cafe_total = get16(buf + o); o += 2;
    g->tours_done_mask = get16(buf + o); o += 2;
    g->cs_branch = (uint8_t)(buf[o++] & 1);
    g->mail_n = (uint8_t)(buf[o++] % (MAIL_MAX + 1));
    for (i = 0; i < MAIL_MAX; i++) {
        g->mail[i].cons = buf[o++]; g->mail[i].tmpl = buf[o++];
        g->mail[i].gift = buf[o++]; g->mail[i].read = (uint8_t)(buf[o++] & 1);
        if (g->mail[i].cons >= CONS_TOTAL) g->mail[i].cons = CONS_IEUNG;
        if (g->mail[i].gift >= IT_COUNT) g->mail[i].gift = IT_NONE;
    }
    g->outbox_cons = buf[o++]; g->outbox_tmpl = buf[o++]; g->letter_pending = (uint8_t)(buf[o++] & 1);
    g->cmail_cons = buf[o++]; g->cmail_tmpl = buf[o++]; g->cmail_gift = buf[o++];
    if (g->outbox_cons >= CONS_TOTAL) g->outbox_cons = 0;
    if (g->cmail_cons >= CONS_TOTAL) g->cmail_cons = 0;
    if (g->cmail_gift >= IT_COUNT) g->cmail_gift = IT_NONE;
    g->camp_visitor = (buf[o] == 0xFF || buf[o] >= CONS_TOTAL) ? -1 : (int8_t)buf[o]; o++;
    g->camp_day = buf[o++];
    for (i = 0; i < SAVE_NAME_CAP; i++) g->player_name[i] = (char)buf[o++];
    g->player_name[SAVE_NAME_CAP - 1] = 0;
    for (i = 0; i < SAVE_NAME_CAP; i++) g->town_name[i] = (char)buf[o++];
    g->town_name[SAVE_NAME_CAP - 1] = 0;
    g->player_name[sizeof(g->player_name) - 1] = 0;
    g->town_name[sizeof(g->town_name) - 1] = 0;

    g->save_loaded = 1;
    g->cam_x_q8 = g->px << 8;
    g->camera_snap = 1;
    g->moving = 0;
    g->state = ST_PLAY;
    g->bot_mode = BOT_HUD;
    return 1;
}

/* ====================================================================== */
/*  cross-game read-only links                                             */
/* ====================================================================== */
static const char *const pet_name_syms[57] = {
    "", "A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M",
    "N", "O", "P", "Q", "R", "S", "T", "U", "V", "W", "X", "Y", "Z",
    "0", "1", "2", "3", "4", "5", "6", "7", "8", "9", " ",
    "앱", "트", "래", "버", "민", "게", "임", "그", "킬", "러",
    "권", "팝", "은", "우", "대", "표", "님", "주", "인"
};
static void pet_name_unpack(uint32_t packed, char *dst, int cap)
{
    int k, n = 0;
    if (cap <= 0) return;
    dst[0] = 0;
    for (k = 0; k < 5; k++) {
        int sym = (int)((packed >> (k * 6)) & 63u);
        const char *ss;
        if (sym <= 0 || sym >= 57) break;
        ss = pet_name_syms[sym];
        while (*ss) {
            if (n + 1 >= cap) { dst[n] = 0; return; }
            dst[n++] = *ss++;
        }
    }
    dst[n] = 0;
}

int pet_link_parse(const uint8_t *buf, int len, PetLink *out)
{
    uint16_t ver, size;
    uint32_t crc, level;
    int stage, form;
    if (!out) return 0;
    out->linked = 0; out->stage = 0; out->level = 0; out->secret_form = 0;
    out->owner_set = 0; out->owner[0] = 0;
    if (!buf || len != PET_SAVE_SIZE) return 0;
    if (buf[0] != 'T' || buf[1] != 'R' || buf[2] != 'V' || buf[3] != 'P') return 0;
    ver = get16(buf + 4);
    size = get16(buf + 6);
    if (ver != 3 || size != PET_SAVE_SIZE) return 0;
    crc = get32(buf + PET_SAVE_OFF_CRC);
    if (crc != game_crc32(buf + 12, PET_SAVE_SIZE - 12)) return 0;
    stage = (int)buf[PET_SAVE_OFF_STAGE];
    level = get32(buf + PET_SAVE_OFF_LEVEL);
    form = (int)buf[PET_SAVE_OFF_FORM];
    if (stage < 0 || stage > 3) return 0;
    if (level > 99u) return 0;
    if (form < 0 || form > 3) return 0;
    if (stage < 3) form = 0;
    out->linked = 1;
    out->stage = stage;
    out->level = (level < 1u) ? 1 : (int)level;
    out->secret_form = form;
    if (buf[PET_SAVE_OFF_OWNER_SET] == 1) {
        pet_name_unpack(get32(buf + PET_SAVE_OFF_OWNER), out->owner, (int)sizeof(out->owner));
        if (out->owner[0]) out->owner_set = 1;
    }
    return 1;
}

int forest_link_parse(const uint8_t *buf, int len, ForestLink *out)
{
    int o, i;
    if (!out) return 0;
    out->linked = 0; out->chapter = 0; out->coins = 0; out->pname[0] = 0; out->tname[0] = 0;
    if (!buf || (len != FOREST_SAVE_V1_SIZE && len != FOREST_SAVE_SIZE)) return 0;
    if (buf[0] != 'P' || buf[1] != 'K' || buf[2] != 'F' || buf[3] != 'R') return 0;
    if (get16(buf + 4) != (len == FOREST_SAVE_V1_SIZE ? 1 : 2)) return 0;
    if (get16(buf + 6) != (uint16_t)len) return 0;
    if (get32(buf + 8) != game_crc32(buf + 12, len - 12)) return 0;
    out->linked = 1;
    out->coins = get32(buf + 16);
    out->chapter = buf[FOREST_OFF_CHAPTER];
    o = FOREST_OFF_PNAME;
    for (i = 0; i < 23; i++) out->pname[i] = (char)buf[o + i];
    out->pname[23] = 0;
    o = FOREST_OFF_TNAME;
    for (i = 0; i < 23; i++) out->tname[i] = (char)buf[o + i];
    out->tname[23] = 0;
    return 1;
}

void game_link_pet_info(Game *g, const PetLink *info)
{
    if (!info || !info->linked) { memset(&g->pet, 0, sizeof(g->pet)); return; }
    g->pet = *info;
}
void game_link_forest_info(Game *g, const ForestLink *info)
{
    if (!info || !info->linked) { memset(&g->forest, 0, sizeof(g->forest)); return; }
    g->forest = *info;
}

/*
 * cutscene.c - PICKLE FOREST: NEW LEAF DS dedicated cutscene engine and the
 * 12 story cutscenes (CS01..CS12) of 「잊혀진 설계도와 420번째 종소리」.
 *
 * Beat kinds: letterbox bars, camera pan, walk-in / walk-out, 3+ portrait
 * expressions, typewriter dialogue with per-speaker pitch blips, weather &
 * lighting shifts, fades, flashes, screen shake, 2-way branch choices and
 * name / town / hat-colour input (handled by the bottom screen picker).
 */
#include <string.h>
#include "game.h"

#define B_SAY(sp, ex, t)          { CB_SAY, (sp), (ex), 0, 0, 0, (t), 0, 0 }
#define B_CHOICE(sp, ex, t, c0, c1) { CB_CHOICE, (sp), (ex), 0, 0, 0, (t), (c0), (c1) }
#define B_SHOW(c, x, ex)          { CB_SHOW, 0, (ex), (c), (x), 0, 0, 0, 0 }
#define B_EXPR(c, ex)             { CB_EXPR, 0, (ex), (c), 0, 0, 0, 0, 0 }
#define B_HIDE(c)                 { CB_HIDE, 0, 0, (c), 0, 0, 0, 0, 0 }
#define B_WALKIN(c, x, f)         { CB_WALKIN, 0, 0, (c), (x), (f), 0, 0, 0 }
#define B_WALKOUT(c, f)           { CB_WALKOUT, 0, 0, (c), 0, (f), 0, 0, 0 }
#define B_CAM(x, f)               { CB_CAM, 0, 0, 0, (x), (f), 0, 0, 0 }
#define B_WAIT(f)                 { CB_WAIT, 0, 0, 0, 0, (f), 0, 0, 0 }
#define B_FADE(a, f)              { CB_FADE, 0, 0, (a), 0, (f), 0, 0, 0 }
#define B_FLASH(f)                { CB_FLASH, 0, 0, 0, 0, (f), 0, 0, 0 }
#define B_MOOD(l, w)              { CB_MOOD, 0, 0, (l), (w), 0, 0, 0, 0 }
#define B_INPUT(m)                { CB_INPUT, 0, 0, (m), 0, 0, 0, 0, 0 }
#define B_SFX(s)                  { CB_SFX, 0, 0, (s), 0, 0, 0, 0, 0 }
#define B_SCENE(s)                { CB_SCENE, 0, 0, (s), 0, 0, 0, 0, 0 }
#define B_BARS(on)                { CB_BARS, 0, 0, (on), 0, 0, 0, 0, 0 }
#define B_SHAKE(f)                { CB_SHAKE, 0, 0, 0, 0, (f), 0, 0, 0 }
#define B_HIDEALL                 { CB_HIDEALL, 0, 0, 0, 0, 0, 0, 0, 0 }
#define B_SKIPIF(br)              { CB_SKIPIF, 0, 0, (br), 0, 0, 0, 0, 0 }

/* ====================================================================== */
/*  CS01 노란 막차와 잃어버린 표                                            */
/* ====================================================================== */
static const CutBeat kCs01[] = {
    B_BARS(1), B_WAIT(20),
    B_SAY(-1, 0, "칙—칙… 밤기차가 느릿느릿 달리고 있어요."),
    B_SAY(-1, 0, "창밖에는 별이 총총, 노란 막차의 의자는 폭신폭신."),
    B_WALKIN(CONS_TIEUT, 190, 40),
    B_SAY(CONS_TIEUT, 1, "어서 오세요, 손님! 이 밤의 마지막 막차, 트래버호입니다."),
    B_SAY(CONS_TIEUT, 2, "표를 좀 볼까요? …어라? 주머니가 텅 비었네요?"),
    B_SAY(-1, 0, "아, 큰일! 표를 잃어버렸어요. 그런데 트래버가 부드럽게 웃어요."),
    B_SAY(CONS_TIEUT, 1, "괜찮아요. 표 대신 세 가지만 알려 주세요. 새 촌장님의 이름은요?"),
    B_INPUT(1),
    B_SAY(CONS_TIEUT, 1, "좋아요! 그럼 앞으로 살게 될 마을의 이름은 무엇인가요?"),
    B_INPUT(2),
    B_SAY(CONS_TIEUT, 0, "그리고 촌장님 모자의 색깔! 어떤 색이 마음에 드세요?"),
    B_INPUT(3),
    B_SAY(CONS_TIEUT, 1, "완벽해요! 마을의 새 촌장님, 탄생입니다!"),
    B_SAY(CONS_TIEUT, 0, "사실… 이 표는 잃어버린 게 아니에요. 마을이 오래전부터 촌장님을 기다리고 있었거든요."),
    B_SFX(SFX_BELL),
    B_SAY(-1, 0, "칙칙— 폭—! 기차는 오래 잠들어 있던 마을의 간이역에 멈춰 섰어요."),
    B_SAY(CONS_TIEUT, 1, "도착했어요! 저기 사무소의 불빛이 보이죠? 행운을 빌어요, 촌장님!"),
    B_EXPR(CONS_TIEUT, 1),
    B_FADE(0, 24), B_WAIT(28)
};

/* ====================================================================== */
/*  CS02 녹슨 촌장 사무소와 ㅇ 이응이의 첫 부탁                             */
/* ====================================================================== */
static const CutBeat kCs02[] = {
    B_BARS(1), B_FADE(1, 20), B_WAIT(16),
    B_SAY(-1, 0, "마을 한가운데, 녹슨 간판이 달린 촌장 사무소."),
    B_WALKIN(CONS_IEUNG, 140, 36),
    B_SAY(CONS_IEUNG, 2, "앗! 정말 오셨네요! 노란 막차를 타고 오신 새 촌장님이죠?"),
    B_SAY(CONS_IEUNG, 1, "저는 촌장 비서, 이응이예요. 이 마을의 자그마한 일을 모두 맡아 왔지요."),
    B_EXPR(CONS_IEUNG, 3),
    B_SAY(CONS_IEUNG, 3, "보이시나요? 광장에는 잡초가 무성하고, 철길은 끊어졌어요. 주민들은 저마다 마음을 닫았고요."),
    B_SAY(CONS_IEUNG, 0, "옛날엔 14자음 피클들이 모여 '조합의 종탑'을 세우고, 420번째 종소리로 마을을 지켰대요."),
    B_SAY(CONS_IEUNG, 3, "하지만 그날의 폭풍우 뒤로… 모두가 그 소리를 잊어버렸어요."),
    B_EXPR(CONS_IEUNG, 1),
    B_SAY(CONS_IEUNG, 1, "그래서 부탁드려요! 이 마을의 새 촌장님이 되어 주세요!"),
    B_CHOICE(CONS_IEUNG, 1, "촌장님, 이 부탁을 들어 주시겠어요?", "맡겨 주세요!", "조금 생각해 볼게요"),
    B_SKIPIF(1),
    B_EXPR(CONS_IEUNG, 1),
    B_SKIPIF(1),
    B_SAY(CONS_IEUNG, 1, "정말요?! 와아—! 감사해요, 촌장님! 마을에 다시 불빛이 켜질 것 같아요!"),
    B_SKIPIF(0),
    B_EXPR(CONS_IEUNG, 3),
    B_SKIPIF(0),
    B_SAY(CONS_IEUNG, 3, "…괜찮아요. 갑작스러운 부탁이었죠. 그래도 ㅇ 이응이의 눈은 아직 희망을 놓지 않았어요."),
    B_EXPR(CONS_IEUNG, 1),
    B_SAY(CONS_IEUNG, 1, "먼저 광장 서쪽, 오솔길 끝에 촌장님의 텐트를 칠 자리를 준비해 둘게요."),
    B_SAY(CONS_IEUNG, 0, "그 자리로 가서 A 버튼으로 텐트를 쳐 주세요! 그다음 사무소로 오시면 취임식을 해 드릴게요."),
    B_FADE(0, 20), B_WAIT(20)
};

/* ====================================================================== */
/*  CS03 박물관 관장 ㅂ 비읍이의 빈 전시관 고백                             */
/* ====================================================================== */
static const CutBeat kCs03[] = {
    B_BARS(1), B_FADE(1, 16), B_WAIT(14),
    B_SAY(-1, 0, "마을 한쪽, ㅂ 비읍이의 작은 전시관. 유리장은 텅 비어 있어요."),
    B_SHOW(CONS_BIEUP, 140, 3),
    B_SAY(CONS_BIEUP, 3, "…첫 기증이에요. 고마워요, 촌장님. 정말 예쁜 유물이네요."),
    B_SAY(CONS_BIEUP, 0, "사실 이 전시관에는 자랑할 만한 물건이 하나도 없었어요. 그날의 폭풍우가 모든 기록을 쓸어 가 버렸거든요."),
    B_EXPR(CONS_BIEUP, 2),
    B_SAY(CONS_BIEUP, 2, "물고기 12종, 곤충 12종, 화석 8종, 그리고 조합 유물 4종… 도감 36종이 모두 모이면 잃어버린 마을의 기억이 되살아난다는 전설이 있어요."),
    B_SAY(CONS_BIEUP, 0, "저는 그 전설을 믿어요. 촌장님이 모아 주실 수 있나요?"),
    B_SAY(-1, 0, "ㅂ 비읍이의 안경 너머로 눈동자가 반짝였어요."),
    B_EXPR(CONS_BIEUP, 1),
    B_SAY(CONS_BIEUP, 1, "기증은 저에게 말을 걸어 주세요. 미감정 화석의 감정도 제가 맡을게요!"),
    B_FADE(0, 18), B_WAIT(18)
};

/* ====================================================================== */
/*  CS04 첫 마을 조례 선포식 — 광장의 박수                                  */
/* ====================================================================== */
static const CutBeat kCs04[] = {
    B_BARS(1), B_FADE(1, 16), B_WAIT(12),
    B_SAY(-1, 0, "광장에 주민들이 하나둘 모여들어요."),
    B_WALKIN(CONS_NIEUN, 62, 30), B_WALKIN(CONS_BIEUP, 196, 30), B_WALKIN(CONS_JIEUT, 128, 24),
    B_SAY(CONS_NIEUN, 1, "촌장님! 드디어 우리 마을에 조례가 생기네요!"),
    B_SAY(CONS_JIEUT, 1, "와아, 새 오두막도 큰길만 해요! 촌장님 멋져요!"),
    B_SAY(CONS_BIEUP, 0, "조례는 마을의 약속이에요. 어떤 마을을 만들지 모두에게 알려 주세요."),
    B_SAY(-1, 0, "촌장님이 고르신 조례가 광장에 울려 퍼집니다."),
    B_SAY(CONS_NIEUN, 1, "짝짝짝—! 새 조례를 함께 지켜요!"),
    B_SFX(SFX_CHIME),
    B_SAY(-1, 0, "광장에 따뜻한 박수가 울려 퍼졌어요."),
    B_SAY(CONS_BIEUP, 1, "이 기세라면 끊어진 철길 너머 '상점가'도 곧 열 수 있을 거예요!"),
    B_SAY(-1, 0, "그 말을 듣자, 북쪽 철도 건널목의 낡은 신호등이 깜빡였어요."),
    B_FADE(0, 18), B_WAIT(18)
};

/* ====================================================================== */
/*  CS05 철도 건널목 신호등이 다시 켜진 날                                  */
/* ====================================================================== */
static const CutBeat kCs05[] = {
    B_BARS(1), B_FADE(1, 14), B_WAIT(12),
    B_SAY(-1, 0, "끊어졌던 철길. 녹슨 건널목 신호등이 조용히 서 있어요."),
    B_SFX(SFX_BELL), B_FLASH(14),
    B_SAY(-1, 0, "삐-익… 두-우-웅—! 신호등에 다시 불이 들어왔어요!"),
    B_WALKIN(CONS_MIEUM, 62, 28), B_WALKIN(CONS_SIOT, 196, 28),
    B_SAY(CONS_MIEUM, 1, "어서 오세요, 촌장님! 피클 마트가 모처럼 문을 활짝 열었어요!"),
    B_SAY(CONS_SIOT, 1, "멋쟁이 옷가게도 문 열었어요! 오늘은 어떤 스타일로 변신해 볼까요?"),
    B_WALKIN(CONS_TIEUT, 128, 24),
    B_SAY(CONS_TIEUT, 1, "트래버 카페도 손님을 기다리고 있어요. 커피 한 잔 어떠세요?"),
    B_SAY(CONS_IEUNG, 1, "건너편은 '상점가'예요! 마트, 옷가게, 카페, 우체국, 박물관이 한자리에 모여 있지요."),
    B_SAY(-1, 0, "오래 닫혔던 상점가의 불빛이 하나, 둘 켜졌어요."),
    B_SAY(CONS_IEUNG, 0, "촌장님, 마트에서 장도 보고, 옷가게에서 변신하고, 첫 공공사업도 지어 보세요!"),
    B_FADE(0, 18), B_WAIT(18)
};

/* ====================================================================== */
/*  CS06 트래버 카페 한밤의 비밀 대화 — ㄱ과 ㅎ의 엇갈린 기억               */
/* ====================================================================== */
static const CutBeat kCs06[] = {
    B_BARS(1), B_FADE(1, 16), B_WAIT(12),
    B_SAY(-1, 0, "알바를 마치고 카페 문을 닫으려던 한밤… 낯익은 두 그림자가 창가에 앉아 있어요."),
    B_SHOW(CONS_GIYEOK, 58, 3), B_SHOW(CONS_HIEUH, 198, 3), B_SHOW(CONS_TIEUT, 128, 0),
    B_SAY(CONS_TIEUT, 0, "촌장님, 저분들은 마을의 두 원로예요. 커피를 드리다 오래된 이야기를 들었어요."),
    B_SAY(CONS_GIYEOK, 3, "그날 폭풍우가 오기 전, 종은 분명 419번 울렸어. 내가 직접 세었으니 틀림없네."),
    B_SAY(CONS_HIEUH, 3, "아니야, 기역이. 나는 420번째 종소리를 들었어. 마지막 소리에 바다가 잠잠해졌다고!"),
    B_SAY(CONS_GIYEOK, 0, "네가 늙어 귀가 먹었지! 420번째 종은… 아예 울리지 못했어."),
    B_EXPR(CONS_HIEUH, 2),
    B_SAY(CONS_HIEUH, 2, "그게 아니야! 누군가 마지막 종을 대신 울려 주었어. 그 이름이… 기억이 안 나."),
    B_SAY(CONS_TIEUT, 0, "두 분이 말한 종소리, 하나는 419, 하나는 420… 어느 쪽이 진실일까요?"),
    B_SAY(-1, 0, "두 원로는 서로를 보지 않고, 각자 다른 기억 속에 갇혀 있었어요."),
    B_SAY(CONS_TIEUT, 1, "촌장님, 이 수수께끼의 답은 '조합 유물'에 있을지도 모르겠어요."),
    B_SFX(SFX_BELL),
    B_SAY(-1, 0, "밤이 깊어 갔어요. 이상하게도, 그날의 종소리가 귓가에 맴도는 밤이었습니다."),
    B_FADE(0, 20), B_WAIT(20)
};

/* ====================================================================== */
/*  CS07 강 건너 돌다리 개통 & 캠핑장 첫 모닥불                            */
/* ====================================================================== */
static const CutBeat kCs07[] = {
    B_BARS(1), B_FADE(1, 16), B_WAIT(12),
    B_SAY(-1, 0, "강 위에 놓인 돌다리. 단단한 돌이 아치를 이루고 있어요."),
    B_WALKIN(CONS_RIEUL, 58, 28), B_WALKIN(CONS_DIGEUT, 196, 28),
    B_SAY(CONS_RIEUL, 1, "다리를 건너면 우리 마을이 두 배로 넓어졌어요!"),
    B_SAY(CONS_DIGEUT, 1, "이제 강 건너까지 달리기 한 바퀴 완주예요! 헤헤."),
    B_WALKIN(CONS_IEUNG, 128, 22),
    B_SAY(CONS_IEUNG, 1, "마을 등급도 ★3! 주민들이 살 만한 마을이 되었습니다."),
    B_SCENE(SC_CAMP), B_MOOD(CL_NIGHT, CW_FIREFLIES), B_WAIT(24),
    B_SAY(-1, 0, "밤이 되자, 캠핑장에 첫 모닥불이 타오르기 시작했어요."),
    B_HIDEALL,
    B_WALKIN(CONS_JIEUT, 62, 26), B_WALKIN(CONS_KIEUK, 194, 26),
    B_SAY(CONS_JIEUT, 1, "모닥불 냄새 최고! 마시멜로 구워 먹어도 돼요?"),
    B_SAY(CONS_KIEUK, 1, "불꽃이 보글보글… 마음이 따뜻해지는 밤이에요."),
    B_SAY(CONS_RIEUL, 0, "촌장님, 남쪽 바다에 누가 오길 기다리는 것 같아요. 밤마다 파도가 반짝반짝…"),
    B_SAY(-1, 0, "다음은 남쪽 선착장! 420 열대섬이 기다리고 있어요."),
    B_FADE(0, 20), B_WAIT(18)
};

/* ====================================================================== */
/*  CS08 ㅍ 피읖이의 달빛 항해 — 420 열대섬 첫 상륙                        */
/* ====================================================================== */
static const CutBeat kCs08[] = {
    B_BARS(1), B_FADE(1, 16), B_WAIT(12),
    B_SAY(-1, 0, "달빛을 가르며 나룻배가 미끄러집니다. 뱃머리에 ㅍ 피읖이의 등불이 흔들려요."),
    B_SHOW(CONS_PIEUP, 128, 1),
    B_SAY(CONS_PIEUP, 0, "촌장님, 발밑 조심하세요. 이 배는 420번째 달빛만 따라가거든요."),
    B_SAY(CONS_PIEUP, 1, "저기 보이나요? 밤바다에 금빛으로 빛나는 섬이요."),
    B_SAY(-1, 0, "바다 아래로 금빛 물고기들이 따라왔어요. 황금빛 상어 한 마리가 유유히 지나갑니다!"),
    B_SFX(SFX_SPLASH),
    B_SAY(CONS_PIEUP, 1, "'420 열대섬'이에요. 옛날 15번째 피클이 처음 발견했다는 섬이지요."),
    B_EXPR(CONS_PIEUP, 3),
    B_SAY(CONS_PIEUP, 3, "…15번째? 어라, 저도 왜 그런 말을 했는지 모르겠네요."),
    B_SAY(-1, 0, "배가 모래사장에 닿았어요. 야자수 사이로 작은 부스들이 보입니다."),
    B_SAY(CONS_PIEUP, 1, "섬에서는 세 가지 미니게임 투어와 밤바다 낚시를 즐길 수 있어요. 메달도 모으고요!"),
    B_FADE(0, 18), B_WAIT(18)
};

/* ====================================================================== */
/*  CS09 4번째 조합 유물 봉인 해제 — 폭풍우 그날의 진실                    */
/* ====================================================================== */
static const CutBeat kCs09[] = {
    B_BARS(1), B_FADE(1, 16), B_WAIT(14),
    B_SAY(-1, 0, "네 조각의 조합 유물이 박물관 특별 전시실 중앙에 놓였어요."),
    B_SHOW(CONS_BIEUP, 128, 2),
    B_SAY(CONS_BIEUP, 0, "조합의 첫 받침, 잃어버린 획 조각, 달빛 한지, 그리고 420 종의 혀…"),
    B_SAY(CONS_BIEUP, 2, "이 네 조각이 맞물리자… 받침과 획이 모여 하나의 글자가 됩니다!"),
    B_FLASH(24), B_SFX(SFX_GOLD),
    B_SAY(-1, 0, "'ㅃ'! 두 개의 'ㅂ'이 나란히 선, 아무도 기억하지 못하는 글자!"),
    B_EXPR(CONS_BIEUP, 3),
    B_SAY(CONS_BIEUP, 3, "그날의 진실이 떠오릅니다… 폭풍우가 마을을 삼키려 하자, 419번째 종에 지친 모두가 쓰러졌지요."),
    B_SAY(CONS_BIEUP, 0, "그때 종탑에 올라간 건 15번째 피클, 쌍비읍 '빠밤이'였어요. 자신의 목소리를 걸고 420번째 종을 울렸지요."),
    B_SAY(CONS_BIEUP, 3, "바다는 잠잠해졌지만… 그 큰 소리에 빠밤이의 존재는 모두의 기억에서 지워지고 말았어요."),
    B_SAY(CONS_BIEUP, 0, "그래서 마을은 15번째를 잊고, 종소리도 멈췄던 거예요."),
    B_SAY(-1, 0, "전시실에 고요가 내려앉았어요. 이제 남은 건, 잊힌 종을 다시 울리는 일."),
    B_FADE(0, 20), B_WAIT(20)
};

/* ====================================================================== */
/*  CS10 ㄱ과 ㅎ의 화해 & ㅃ 빠밤이 각성                                   */
/* ====================================================================== */
static const CutBeat kCs10[] = {
    B_BARS(1), B_FADE(1, 16), B_WAIT(12),
    B_SAY(-1, 0, "거센 바람이 다시 불어옵니다. 종탑 앞, 기역이와 히읗이가 서로를 마주 보았어요."),
    B_SHOW(CONS_GIYEOK, 62, 3), B_SHOW(CONS_HIEUH, 194, 3),
    B_SAY(CONS_GIYEOK, 3, "…내가 틀렸구나, 히읗아. 419번째 종에 지쳐 있던 나는, 고개를 들지 못했어."),
    B_SAY(CONS_HIEUH, 3, "나도 미안해. 마지막 종소리를 들었으면서 누가 울렸는지 기억해 내지 못했어."),
    B_SAY(CONS_HIEUH, 0, "그 소리는… 유난히 부드럽고, 두 번 겹쳐 울리는 소리였어."),
    B_EXPR(CONS_GIYEOK, 2),
    B_SAY(CONS_GIYEOK, 2, "두 번 겹쳐… 'ㅂ'이 두 번? 'ㅃ'…!"),
    B_SFX(SFX_BELL),
    B_MOOD(CL_GOLDEN, CW_SPARKLE), B_FLASH(26), B_SHAKE(18),
    B_WALKIN(CONS_SSANG, 128, 26),
    B_SAY(CONS_SSANG, 1, "…으음? 누가 절 부른 것 같아요. 여기가… 우리 마을이구나!"),
    B_SAY(-1, 0, "황금빛 빛줄기가 종탑 위로 쏟아졌어요. 15번째 피클, 빠밤이가 깨어났습니다!"),
    B_EXPR(CONS_GIYEOK, 1),
    B_SAY(CONS_GIYEOK, 1, "빠밤이! 네가 420번째 종을 울렸구나. 미안하다, 그리고 고맙다!"),
    B_EXPR(CONS_HIEUH, 1),
    B_SAY(CONS_HIEUH, 1, "이제 기억해요. 우리들의 15번째 친구!"),
    B_SAY(CONS_SSANG, 0, "두 사람이 화해한 김에… 남은 준비를 도와줄래요? 420 등대와 황금 종탑, 2층 저택, 그리고 백화점!"),
    B_EXPR(CONS_SSANG, 1),
    B_SAY(CONS_SSANG, 1, "모두 준비되면 황금 종탑 아래에서 종을 울려요. 420번째 종소리를 함께 들어요!"),
    B_FADE(0, 20), B_WAIT(20)
};

/* ====================================================================== */
/*  CS11 420 등대 점등과 420번째 종소리 — 최종 선택지                      */
/* ====================================================================== */
static const CutBeat kCs11[] = {
    B_BARS(1), B_FADE(1, 16), B_WAIT(14),
    B_SAY(-1, 0, "420 등대에 불이 들어오고, 황금 종탑 아래로 열다섯 피클이 모두 모였어요."),
    B_SHOW(CONS_SSANG, 128, 0), B_SHOW(CONS_IEUNG, 58, 1), B_SHOW(CONS_TIEUT, 198, 1),
    B_SAY(CONS_IEUNG, 1, "촌장님, ★5 마을! 420 등대와 황금 종탑, 백화점까지… 모두 해냈어요!"),
    B_SAY(CONS_TIEUT, 1, "종소리를 어떻게 울릴지, 촌장님이 정해 주세요!"),
    B_SAY(-1, 0, "420번째 종을 울리기 직전. 촌장님의 마음속에 두 가지 소원이 떠오릅니다."),
    B_CHOICE(CONS_SSANG, 0, "어떤 소원을 담아 420번째 종소리를 울릴까요?", "마을이 늘 행복하길", "바다의 모든 배가 무사하길"),
    B_SKIPIF(1),
    B_EXPR(CONS_SSANG, 1),
    B_SKIPIF(1),
    B_SAY(CONS_SSANG, 1, "좋아요! 그렇다면 종소리는 마을 가득 행복을 번지게 할 거예요!"),
    B_SKIPIF(0),
    B_EXPR(CONS_SSANG, 1),
    B_SKIPIF(0),
    B_SAY(CONS_SSANG, 1, "좋아요! 그렇다면 종소리는 밤바다의 모든 배를 집으로 이끌 거예요!"),
    B_SFX(SFX_BELL), B_SHAKE(20),
    B_SAY(-1, 0, "둥— 뎅— 둥—! 420번째 종소리가 밤하늘을 가르고 바다 끝까지 울려 퍼졌어요."),
    B_FLASH(26), B_MOOD(CL_GOLDEN, CW_SPARKLE),
    B_SAY(CONS_TIEUT, 1, "들리나요? 420 등대 너머에서 바다가 답을 보내고 있어요!"),
    B_SAY(-1, 0, "종소리와 함께, 잊혀졌던 설계도가 완성되었어요."),
    B_FADE(0, 20), B_WAIT(20)
};

/* ====================================================================== */
/*  CS12 15피클 피클의 숲 대축제 · 불꽃놀이 에필로그 & 스태프 롤            */
/* ====================================================================== */
static const CutBeat kCs12[] = {
    B_BARS(1), B_FADE(1, 16), B_WAIT(12),
    B_MOOD(CL_NIGHT, CW_FIREWORKS),
    B_SAY(-1, 0, "오늘은 마을 최고의 날! 피클의 숲 대축제의 불꽃이 밤하늘에 피어납니다!"),
    B_SFX(SFX_FIREWORK), B_FLASH(12),
    B_SHOW(CONS_SSANG, 128, 1), B_SHOW(CONS_IEUNG, 58, 1), B_SHOW(CONS_TIEUT, 198, 1),
    B_SAY(CONS_SSANG, 1, "와아—! 불꽃이다! 저기 봐요, 420 숫자 불꽃이에요!"),
    B_SKIPIF(1),
    B_EXPR(CONS_IEUNG, 1),
    B_SKIPIF(1),
    B_SAY(CONS_IEUNG, 1, "마을이 늘 행복하길 빌었던 그 종소리… 우리 마을에 이보다 따뜻한 불꽃은 없어요."),
    B_SKIPIF(0),
    B_EXPR(CONS_IEUNG, 1),
    B_SKIPIF(0),
    B_SAY(CONS_IEUNG, 1, "바다의 모든 배가 무사하길 빌었던 그 종소리… 오늘 밤도 어딘가의 배가 이 불빛을 보며 집으로 향하나 봐요."),
    B_SAY(CONS_TIEUT, 1, "촌장님, 열다섯 명이 모두 모였어요! 기역이, 니은이, 디귿이, 리을이, 미음이, 비읍이…"),
    B_SAY(CONS_TIEUT, 1, "…시옷이, 이응이, 지읒이, 치읓이, 키읔이, 트래버, 피읖이, 히읗이, 그리고 빠밤이!"),
    B_SAY(CONS_SSANG, 1, "우리는 다 만들지 않는다. 우리는 조합한다!"),
    B_SFX(SFX_FIREWORK), B_FLASH(16),
    B_SAY(-1, 0, "광장의 열다섯 그림자가 하나로 겹쳐졌어요."),
    B_SAY(-1, 0, "잊혀졌던 420번째 종소리는 이제 해마다 울릴 거예요."),
    B_SAY(-1, 0, "— 튀어나와요 피클의 숲 DS —"),
    B_SAY(-1, 0, "기획 · 개발 · 디자인: 트래버 × 권은우"),
    B_SAY(-1, 0, "폰트: 조합(Johab) 4KB 한글 엔진 — \"우리는 다 만들지 않는다. 우리는 조합한다.\""),
    B_SAY(-1, 0, "· 스태프 롤이 이어집니다 ·"),
    B_FADE(0, 24), B_WAIT(26)
};

typedef struct {
    const char *title;
    uint8_t scene;
    uint8_t light;
    uint8_t weather;
    int beat_n;
    const CutBeat *beats;
} CutsceneDef;

static const CutsceneDef kCuts[CS_COUNT] = {
    { "CS01 노란 막차와 잃어버린 표", SC_TRAIN, CL_NIGHT, CW_CLEAR, (int)(sizeof(kCs01) / sizeof(kCs01[0])), kCs01 },
    { "CS02 녹슨 사무소와 ㅇ 이응이의 첫 부탁", SC_TOWNHALL, CL_DUSK, CW_CLEAR, (int)(sizeof(kCs02) / sizeof(kCs02[0])), kCs02 },
    { "CS03 박물관 ㅂ 비읍이의 고백", SC_MUSEUM, CL_DUSK, CW_CLEAR, (int)(sizeof(kCs03) / sizeof(kCs03[0])), kCs03 },
    { "CS04 첫 조례 선포식 · 광장의 박수", SC_PLAZA, CL_MORNING, CW_PETALS, (int)(sizeof(kCs04) / sizeof(kCs04[0])), kCs04 },
    { "CS05 철도 건널목 신호등이 켜진 날", SC_RAIL, CL_DAY, CW_CLEAR, (int)(sizeof(kCs05) / sizeof(kCs05[0])), kCs05 },
    { "CS06 트래버 카페 한밤의 비밀 대화", SC_CAFE, CL_NIGHT, CW_CLEAR, (int)(sizeof(kCs06) / sizeof(kCs06[0])), kCs06 },
    { "CS07 돌다리 개통 & 캠핑장 첫 모닥불", SC_BRIDGE, CL_DUSK, CW_LEAVES, (int)(sizeof(kCs07) / sizeof(kCs07[0])), kCs07 },
    { "CS08 ㅍ 피읖이의 달빛 항해 420 상륙", SC_SEA, CL_NIGHT, CW_SPARKLE, (int)(sizeof(kCs08) / sizeof(kCs08[0])), kCs08 },
    { "CS09 조합 유물 봉인 해제 · 폭풍우의 진실", SC_MUSEUM_RELIC, CL_GOLDEN, CW_SPARKLE, (int)(sizeof(kCs09) / sizeof(kCs09[0])), kCs09 },
    { "CS10 ㄱ과 ㅎ의 화해 & ㅃ 빠밤이 각성", SC_BELLTOWER, CL_STORM, CW_RAIN, (int)(sizeof(kCs10) / sizeof(kCs10[0])), kCs10 },
    { "CS11 420 등대 점등과 420번째 종소리", SC_LIGHTHOUSE, CL_NIGHT, CW_SPARKLE, (int)(sizeof(kCs11) / sizeof(kCs11[0])), kCs11 },
    { "CS12 15피클 대축제 · 불꽃놀이", SC_FESTIVAL, CL_NIGHT, CW_FIREWORKS, (int)(sizeof(kCs12) / sizeof(kCs12[0])), kCs12 }
};

int cutscene_exists(int id) { return id >= 1 && id <= CS_COUNT; }
const char *cutscene_title(int id) { return cutscene_exists(id) ? kCuts[id - 1].title : ""; }
int cutscene_beat_count(int id, int *has_choice, int *has_input)
{
    const CutsceneDef *d;
    int i, nc = 0, ni = 0;
    if (!cutscene_exists(id)) return 0;
    d = &kCuts[id - 1];
    for (i = 0; i < d->beat_n; i++) {
        if (d->beats[i].kind == CB_CHOICE) nc = 1;
        if (d->beats[i].kind == CB_INPUT) ni++;
    }
    if (has_choice) *has_choice = nc;
    if (has_input) *has_input = ni;
    return d->beat_n;
}

/* --------------------------------------------------------------- engine - */
static int actor_slot(Cutscene *cs, int cons, int add)
{
    int i;
    for (i = 0; i < cs->actor_n; i++) if (cs->actor_cons[i] == cons) return i;
    if (!add || cs->actor_n >= CS_MAX_ACTORS) return -1;
    i = cs->actor_n++;
    cs->actor_cons[i] = cons;
    cs->actor_x[i] = 128;
    cs->actor_from[i] = 128;
    cs->actor_tx[i] = 128;
    cs->actor_expr[i] = 0;
    cs->actor_vis[i] = 0;
    cs->actor_walk_left[i] = 0;
    cs->actor_walk_tot[i] = 0;
    return i;
}

void cutscene_begin(Game *g, int id)
{
    Cutscene *cs = &g->cs;
    const CutsceneDef *def;
    if (!cutscene_exists(id)) return;
    def = &kCuts[id - 1];
    memset(cs, 0, sizeof(*cs));
    cs->active = 1;
    cs->id = id;
    cs->scene = def->scene;
    cs->light = def->light;
    cs->weather = def->weather;
    cs->bar_target = 18;
    cs->bar_h = 0;
    cs->fade = 12;
    cs->fade_to = 0;
    cs->fade_frames = 16;
    cs->branch = (id == 12) ? (int)g->cs_branch : 0;
    g->dlg.active = 0;
    g->bot_mode = BOT_HUD;
    cs->speaker = -1;
}

static void cs_enter_beat(Game *g, const CutBeat *b)
{
    Cutscene *cs = &g->cs;
    int slot;
    switch (b->kind) {
        case CB_SHOW:
            slot = actor_slot(cs, b->a, 1);
            if (slot >= 0) { cs->actor_vis[slot] = 1; cs->actor_x[slot] = b->b; cs->actor_tx[slot] = b->b; cs->actor_from[slot] = b->b; cs->actor_walk_left[slot] = 0; cs->actor_expr[slot] = b->expr; }
            break;
        case CB_WALKIN:
            slot = actor_slot(cs, b->a, 1);
            if (slot >= 0) {
                int from = (b->b < 128) ? -28 : 284;
                cs->actor_vis[slot] = 1;
                cs->actor_from[slot] = from;
                cs->actor_x[slot] = from;
                cs->actor_tx[slot] = b->b;
                cs->actor_walk_tot[slot] = b->c > 0 ? b->c : 24;
                cs->actor_walk_left[slot] = cs->actor_walk_tot[slot];
                cs->actor_expr[slot] = b->expr;
            }
            break;
        case CB_WALKOUT:
            slot = actor_slot(cs, b->a, 0);
            if (slot >= 0) {
                int to = (cs->actor_x[slot] < 128) ? -32 : 288;
                cs->actor_from[slot] = cs->actor_x[slot];
                cs->actor_tx[slot] = to;
                cs->actor_walk_tot[slot] = b->c > 0 ? b->c : 24;
                cs->actor_walk_left[slot] = cs->actor_walk_tot[slot];
            }
            break;
        case CB_HIDE:
            slot = actor_slot(cs, b->a, 0);
            if (slot >= 0) cs->actor_vis[slot] = 0;
            break;
        case CB_HIDEALL: {
            int i;
            for (i = 0; i < cs->actor_n; i++) cs->actor_vis[i] = 0;
            break;
        }
        case CB_EXPR:
            slot = actor_slot(cs, b->a, 0);
            if (slot >= 0) cs->actor_expr[slot] = b->expr;
            break;
        default:
            break;
    }
}

int cutscene_update(Game *g, const GameInput *in)
{
    Cutscene *cs = &g->cs;
    const CutsceneDef *def;
    int kd, i;
    if (!cs->active || !cutscene_exists(cs->id)) return 0;
    def = &kCuts[cs->id - 1];
    cs->frames++;
    kd = in->keys_down;

    /* actors walking */
    for (i = 0; i < cs->actor_n; i++) {
        if (cs->actor_walk_left[i] > 0) {
            int tot = cs->actor_walk_tot[i];
            cs->actor_walk_left[i]--;
            cs->actor_x[i] = cs->actor_from[i] + (cs->actor_tx[i] - cs->actor_from[i]) * (tot - cs->actor_walk_left[i]) / tot;
            if (cs->actor_walk_left[i] <= 0) cs->actor_x[i] = cs->actor_tx[i];
        }
    }
    /* camera, fade, flash, shake, bars */
    if (cs->cam_x != cs->cam_target) {
        int d = cs->cam_target - cs->cam_x;
        int step = d > 0 ? (d > 2 ? 2 : d) : (d < -2 ? -2 : d);
        cs->cam_x += step;
    }
    if (cs->fade != cs->fade_to) {
        int step = (16 + (cs->fade_frames > 0 ? cs->fade_frames : 1) - 1) / (cs->fade_frames > 0 ? cs->fade_frames : 1);
        if (step < 1) step = 1;
        if (cs->fade < cs->fade_to) { cs->fade += step; if (cs->fade > cs->fade_to) cs->fade = cs->fade_to; }
        else { cs->fade -= step; if (cs->fade < cs->fade_to) cs->fade = cs->fade_to; }
    }
    if (cs->flash > 0) cs->flash--;
    if (cs->shake > 0) cs->shake--;
    if (cs->bar_h < cs->bar_target) cs->bar_h++;
    else if (cs->bar_h > cs->bar_target) cs->bar_h--;

    /* picker active: wait for game_input_done() */
    if (cs->wait_input == 2) return 1;

    if (cs->wait_input == 1) {
        if (cs->shown < cs->text_len) {
            if ((cs->frames % 2) == 0) {
                cs->shown++;
                if ((cs->shown % 3) == 0) {
                    game_sfx(g, SFX_TALK);
                    g->talk_pitch = 430 + (cs->speaker >= 0 ? cs->speaker * 26 : 0) + cs->expr * 40;
                }
            }
        }
        if (cs->nchoice > 1) {
            if (kd & GK_UP) { cs->sel = (cs->sel + cs->nchoice - 1) % cs->nchoice; game_sfx(g, SFX_CLICK); }
            if (kd & GK_DOWN) { cs->sel = (cs->sel + 1) % cs->nchoice; game_sfx(g, SFX_CLICK); }
            if (kd & GK_A) {
                if (cs->shown < cs->text_len) cs->shown = cs->text_len;
                else { cs->branch = cs->sel; cs->wait_input = 0; cs->choice_made = 1; game_sfx(g, SFX_CLICK); }
            } else if (in->touch_down) {
                if (cs->shown < cs->text_len) cs->shown = cs->text_len;
                else {
                    for (i = 0; i < 2; i++) {
                        int x, y, w, h; dlg_button_rect(2, i, &x, &y, &w, &h);
                        if (in->tx >= x && in->tx < x + w && in->ty >= y && in->ty < y + h) {
                            cs->branch = i; cs->wait_input = 0; cs->choice_made = 1; game_sfx(g, SFX_CLICK);
                        }
                    }
                }
            }
        } else {
            if ((kd & GK_A) || in->touch_down) {
                if (cs->shown < cs->text_len) cs->shown = cs->text_len;
                else { cs->wait_input = 0; game_sfx(g, SFX_CLICK); }
            }
        }
        return 1;
    }
    if (cs->wait_frames > 0) { cs->wait_frames--; return 1; }

    /* process beats until one blocks */
    while (cs->beat_i < def->beat_n) {
        const CutBeat *b = &def->beats[cs->beat_i];
        cs->beat_i++;
        switch (b->kind) {
            case CB_SAY:
            case CB_CHOICE:
                cs->speaker = b->speaker;
                cs->expr = b->expr;
                cs->text = b->text ? b->text : "";
                cs->text_len = nl_utf8_count(cs->text);
                cs->shown = 0;
                cs->wait_input = 1;
                cs->sel = 0;
                if (b->kind == CB_CHOICE) { cs->nchoice = 2; cs->choice[0] = b->ch0; cs->choice[1] = b->ch1; }
                else cs->nchoice = 0;
                return 1;
            case CB_INPUT:
                cs->input_mode = b->a;
                cs->wait_input = 2;
                g->dlg.active = 0;
                g->bot_mode = BOT_PICKER;
                g->picker_for = (b->a == 1) ? 3 : (b->a == 2 ? 4 : 5);
                g->picker_sel = 0;
                g->picker_len = 0;
                g->picker_buf[0] = 0;
                g->picker_color = g->player_color;
                return 1;
            case CB_WAIT:
                cs->wait_frames = b->c > 0 ? b->c : 1;
                return 1;
            case CB_FADE:
                cs->fade_to = b->a ? 0 : 16;
                cs->fade_frames = b->c > 0 ? b->c : 12;
                if (b->a == 0) { cs->wait_frames = cs->fade_frames + 2; return 1; }
                break;
            case CB_CAM:
                cs->cam_target = b->b;
                break;
            case CB_MOOD:
                cs->light = b->a;
                cs->weather = b->b;
                break;
            case CB_SCENE:
                cs->scene = b->a;
                break;
            case CB_BARS:
                cs->bar_target = b->a ? 18 : 0;
                break;
            case CB_FLASH:
                cs->flash = b->c > 0 ? b->c : 12;
                break;
            case CB_SHAKE:
                cs->shake = b->c > 0 ? b->c : 14;
                break;
            case CB_SFX:
                game_sfx(g, b->a);
                break;
            case CB_SKIPIF:
                if (cs->branch == b->a) cs->beat_i++;   /* skip the next beat */
                break;
            case CB_SHOW: case CB_WALKIN: case CB_WALKOUT: case CB_HIDE: case CB_HIDEALL: case CB_EXPR:
                cs_enter_beat(g, b);
                break;
            default:
                break;
        }
    }
    /* end of cutscene */
    {
        int id = cs->id;
        if (id == 11) g->cs_branch = (uint8_t)(cs->branch & 1);
        cs->active = 0;
        cs->ended = 1;
        g->bot_mode = BOT_HUD;
        game_cutscene_finish(g, id);
    }
    (void)in;
    return 1;
}

void cutscene_skip(Game *g)
{
    Cutscene *cs = &g->cs;
    int id;
    if (!cs->active) return;
    id = cs->id;
    if (id == 11) g->cs_branch = (uint8_t)(cs->branch & 1);
    cs->active = 0;
    cs->ended = 1;
    g->bot_mode = BOT_HUD;
    game_cutscene_finish(g, id);
}

int game_start_cutscene(Game *g, int id)
{
    if (!cutscene_exists(id)) return 0;
    g->dlg.active = 0;
    g->dlg.script = 0;
    cutscene_begin(g, id);
    return 1;
}

void game_input_done(Game *g, int picker_for)
{
    Cutscene *cs = &g->cs;
    (void)picker_for;
    if (!cs->active) { g->bot_mode = BOT_HUD; return; }
    cs->input_mode = 0;
    cs->wait_input = 0;
    g->bot_mode = BOT_HUD;
}

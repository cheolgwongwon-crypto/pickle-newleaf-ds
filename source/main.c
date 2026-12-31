/*
 * main.c - PICKLE FOREST: NEW LEAF DS+ (튀어나와요 피클의 숲 DS+) v1.1.0 - GX hardware 3D
 *          Nintendo DS / DSi platform layer.
 *
 * Same proven architecture as PICKLE FOREST DS / TREVOR TOWN DS / BUG CSI DS:
 *  - Both screens: MODE_5_2D + BgType_Bmp16 (256x256 16bpp bitmap), rendered
 *    into 32-byte aligned RAM framebuffers, flushed from cache and pushed to
 *    VRAM with 32-bit DMA during VBlank.
 *  - All audio is NDS PSG hardware; no external sound files.
 *  - calico / libnds v2 owns timers 2 and 3: time uses tickGetCount() via
 *    clock60.h (60 Hz catch-up clock), RNG stirred from the tick counter.
 *  - SD save: pickle_newleaf.sav ("PKNL" magic, version, size 384, CRC32),
 *    temp file + rename; RAM mode if fatInitDefault() fails.
 *  - READ-ONLY bonus links: trevor_pet.sav (TRVP v3, 336 B) and
 *    pickle_forest.sav (PKFR v1/v2) are only ever read, never written.
 */
#include <nds.h>
#include <fat.h>
#include <stdint.h>
#include <stdio.h>

#include "game.h"
#include "clock60.h"
#include "gx3d.h"

#define FB_BYTES (SCREEN_W * SCREEN_H * 2)
#define CLOCK_MAX_FRAMES CLOCK60_MAX_FRAMES

static u16 top_fb[SCREEN_W * SCREEN_H] __attribute__((aligned(32)));
static u16 bot_fb[SCREEN_W * SCREEN_H] __attribute__((aligned(32)));

static Game game_data;

/* ------------------------------------------------------------ PSG sound fx */
typedef struct { int ch; u16 f0, f1; int frames, total; } Voice;
static Voice voices[4];

static const u16 chime_f[]   = { 988, 1319, 1568 };
static const u8  chime_d[]   = { 4, 4, 10 };
static const u16 chapter_f[] = { 523, 659, 784, 1047, 1319 };
static const u8  chapter_d[] = { 5, 5, 5, 5, 16 };
static const u16 save_f[]    = { 1319, 1568 };
static const u8  save_d[]    = { 6, 12 };
static const u16 catch_f[]   = { 784, 988, 1175, 1568, 1976 };
static const u8  catch_d[]   = { 4, 4, 4, 4, 14 };
static const u16 buy_f[]     = { 1047, 1319, 1568, 2093 };
static const u8  buy_d[]     = { 4, 4, 4, 12 };
static const u16 gold_f[]    = { 440, 554, 659, 880, 1109, 1319, 1760 };
static const u8  gold_d[]    = { 5, 5, 5, 5, 5, 5, 22 };
static const u16 bell_f[]    = { 392, 392, 523, 392 };
static const u8  bell_d[]    = { 14, 14, 20, 30 };

static const u16 *j_f;
static const u8  *j_d;
static int j_n, j_i;

static void voice_stop(int i)
{
    if (voices[i].ch >= 0) { soundKill(voices[i].ch); voices[i].ch = -1; }
}
static void voices_stop_all(void) { int i; for (i = 0; i < 4; i++) voice_stop(i); }
static void voice_play(int slot, DutyCycle duty, u16 f0, u16 f1, u8 vol, int frames)
{
    int ch;
    voice_stop(slot);
    ch = soundPlayPSG(duty, f0, vol, 64);
    voices[slot].ch = ch; voices[slot].f0 = f0; voices[slot].f1 = f1;
    voices[slot].frames = frames; voices[slot].total = frames;
}
static void voice_noise(int slot, u16 freq, u8 vol, int frames)
{
    int ch;
    voice_stop(slot);
    ch = soundPlayNoise(freq, vol, 64);
    voices[slot].ch = ch; voices[slot].f0 = freq; voices[slot].f1 = freq;
    voices[slot].frames = frames; voices[slot].total = frames;
}
static void jingle_start(const u16 *f, const u8 *d, int n)
{
    voice_stop(2);
    j_f = f; j_d = d; j_n = n; j_i = 0;
}
static void voices_update(void)
{
    int i;
    for (i = 0; i < 4; i++) {
        if (voices[i].ch < 0) continue;
        if (--voices[i].frames <= 0) { voice_stop(i); continue; }
        if (voices[i].f1 != voices[i].f0) {
            int t = voices[i].total - voices[i].frames;
            u16 f = (u16)((int)voices[i].f0 + ((int)voices[i].f1 - (int)voices[i].f0) * t / voices[i].total);
            soundSetFreq(voices[i].ch, f);
        }
    }
    if (j_f && j_i >= j_n && voices[2].ch < 0) j_f = 0;
    if (j_f && voices[2].ch < 0 && j_i < j_n) {
        voice_play(2, DutyCycle_25, j_f[j_i], j_f[j_i], 104, j_d[j_i]);
        j_i++;
    }
}
static void handle_sfx(const Game *g, int id)
{
    if (!(g->flags & F_SOUND)) return;
    switch (id) {
        case SFX_STEP: voice_noise(0, 2600, 22, 2); break;
        case SFX_TALK: voice_play(0, DutyCycle_25, (u16)(g->talk_pitch > 0 ? g->talk_pitch : 740), (u16)(g->talk_pitch > 0 ? g->talk_pitch + 60 : 860), 44, 3); break;
        case SFX_CHIME: jingle_start(chime_f, chime_d, 3); break;
        case SFX_SPLASH: voice_noise(3, 700, 58, 8); voice_play(0, DutyCycle_25, 320, 120, 70, 10); break;
        case SFX_CHAPTER: jingle_start(chapter_f, chapter_d, 5); break;
        case SFX_SAVE: jingle_start(save_f, save_d, 2); break;
        case SFX_CLICK: voice_play(0, DutyCycle_50, 880, 1320, 70, 5); break;
        case SFX_ERROR: voice_play(0, DutyCycle_25, 200, 140, 84, 8); voice_play(1, DutyCycle_25, 160, 110, 76, 12); break;
        case SFX_CAST: voice_play(0, DutyCycle_25, 320, 640, 54, 8); break;
        case SFX_BITE: voice_play(0, DutyCycle_50, 1320, 1760, 84, 6); voice_play(1, DutyCycle_50, 1760, 1320, 80, 8); break;
        case SFX_CATCH: jingle_start(catch_f, catch_d, 5); break;
        case SFX_PLANT: voice_noise(3, 1500, 40, 4); voice_play(0, DutyCycle_25, 440, 660, 60, 6); break;
        case SFX_GATHER: voice_play(0, DutyCycle_25, 660, 990, 58, 5); break;
        case SFX_BUY: jingle_start(buy_f, buy_d, 4); break;
        case SFX_FIREWORK: voice_noise(3, 900, 52, 10); voice_play(0, DutyCycle_25, 1200, 400, 58, 10); break;
        case SFX_GOLD: jingle_start(gold_f, gold_d, 7); break;
        case SFX_OPEN: voice_play(0, DutyCycle_25, 440, 880, 56, 6); break;
        case SFX_BELL: jingle_start(bell_f, bell_d, 4); break;
        default: break;
    }
}

/* --------------------------------------------------------- SD save / load */
static int save_read_file(Game *g)
{
    unsigned char buf[SAVE_FILE_SIZE + 1];
    FILE *f = fopen(SAVE_FILE_NAME, "rb");
    size_t n, extra;
    if (!f) return 0;
    n = fread(buf, 1, sizeof(buf), f);
    extra = fread(buf, 1, 1, f);
    fclose(f);
    if (extra != 0) return 0;
    if (n != SAVE_FILE_SIZE) return 0;
    return game_import_save(g, buf, (int)n);
}
static int save_write_file(const Game *g)
{
    unsigned char buf[SAVE_FILE_SIZE];
    FILE *f;
    size_t w;
    int n, ok;
    n = game_export_save(g, buf, (int)sizeof(buf));
    if (n != SAVE_FILE_SIZE) return 0;
    f = fopen(SAVE_TMP_NAME, "wb");
    if (!f) return 0;
    w = fwrite(buf, 1, (size_t)n, f);
    ok = (w == (size_t)n);
    if (fclose(f) != 0) ok = 0;
    if (!ok) { remove(SAVE_TMP_NAME); return 0; }
    remove(SAVE_FILE_NAME);
    if (rename(SAVE_TMP_NAME, SAVE_FILE_NAME) != 0) {
        remove(SAVE_TMP_NAME);
        f = fopen(SAVE_FILE_NAME, "wb");
        if (!f) return 0;
        w = fwrite(buf, 1, (size_t)n, f);
        ok = (w == (size_t)n);
        if (fclose(f) != 0) ok = 0;
        return ok;
    }
    return 1;
}

/* ---------------------------------------- read-only bonus links --------- */
static int pet_read_file(const char *path, PetLink *out)
{
    unsigned char buf[PET_SAVE_SIZE];
    FILE *f = fopen(path, "rb");
    size_t n, extra;
    if (!f) return 0;
    n = fread(buf, 1, sizeof(buf), f);
    extra = fread(buf, 1, 1, f);
    fclose(f);
    if (extra != 0 || n != PET_SAVE_SIZE) return 0;
    return pet_link_parse(buf, (int)n, out);
}
static int forest_read_file(const char *path, ForestLink *out)
{
    unsigned char buf[FOREST_SAVE_SIZE + 1];
    FILE *f = fopen(path, "rb");
    size_t n, extra;
    if (!f) return 0;
    n = fread(buf, 1, sizeof(buf), f);
    extra = 0;
    if (n == sizeof(buf)) extra = fread(buf, 1, 1, f);
    fclose(f);
    if (extra != 0 || n > FOREST_SAVE_SIZE) return 0;
    if (n != FOREST_SAVE_V1_SIZE && n != FOREST_SAVE_SIZE) return 0;
    return forest_link_parse(buf, (int)n, out);
}
static void links_load(Game *g, int sd_ok)
{
    PetLink pet;
    ForestLink fr;
    int got = 0, gotf = 0;
    if (sd_ok) {
        if (pet_read_file("sd:/roms/nds/" PET_SAVE_FILE_NAME, &pet) || pet_read_file(PET_SAVE_FILE_NAME, &pet)) got = 1;
        if (forest_read_file("sd:/roms/nds/" FOREST_SAVE_FILE_NAME, &fr) || forest_read_file(FOREST_SAVE_FILE_NAME, &fr)) gotf = 1;
    }
    game_link_pet_info(g, got ? &pet : 0);
    game_link_forest_info(g, gotf ? &fr : 0);
}

/* ---------------------------------------------------------------- RNG seed */
static uint32_t seed_mix(uint32_t acc, uint32_t v)
{
    acc ^= v; acc *= 0x9E3779B1u; acc ^= acc >> 15; return acc;
}
static uint32_t seed_from_system(uint16_t keys, uint32_t frame)
{
    u64 t = tickGetCount();
    uint32_t s = (uint32_t)t ^ (uint32_t)(t >> 32);
    s = seed_mix(s, (uint32_t)REG_VCOUNT);
    s = seed_mix(s, (uint32_t)keys);
    s = seed_mix(s, frame);
    return s ^ 0x4200C0DEu;
}

/* ------------------------------------------------------------------- main */
int main(void)
{
    int i;
    int last_sound_on;
    int sd_ok;
    int in3d = 0;
    uint32_t frame_count = 0;
    GameInput in;
    touchPosition tp;
    Clock60 clk;
    int elapsed, tick;

    tp.px = 0; tp.py = 0;
    powerOn(POWER_ALL_2D);
    videoSetMode(MODE_5_2D);
    videoSetModeSub(MODE_5_2D);
    vramSetBankA(VRAM_A_MAIN_BG);
    vramSetBankC(VRAM_C_SUB_BG);
    bgInit(3, BgType_Bmp16, BgSize_B16_256x256, 0, 0);
    bgInitSub(3, BgType_Bmp16, BgSize_B16_256x256, 0, 0);
    lcdMainOnTop();

    soundEnable();
    for (i = 0; i < 4; i++) voices[i].ch = -1;
    j_f = 0; j_n = 0; j_i = 0;

    gfx_clear((uint16_t *)top_fb, RGB15(4, 7, 12));
    gfx_clear((uint16_t *)bot_fb, RGB15(4, 7, 12));
    DC_FlushRange(top_fb, FB_BYTES);
    DC_FlushRange(bot_fb, FB_BYTES);
    swiWaitForVBlank();
    dmaCopyWords(3, top_fb, BG_GFX, FB_BYTES);
    dmaCopyWords(3, bot_fb, BG_GFX_SUB, FB_BYTES);

    tickInit();
    game_init(&game_data);
    game_data.rng ^= seed_from_system(0, 0);
    if (game_data.rng == 0) game_data.rng = 0x4200C0DEu;

    sd_ok = fatInitDefault() ? 1 : 0;
    game_set_save_available(&game_data, sd_ok);
    if (sd_ok) (void)save_read_file(&game_data);
    links_load(&game_data, sd_ok);
    last_sound_on = (game_data.flags & F_SOUND) ? 1 : 0;

    clock60_init(&clk, tickGetCount(), (uint32_t)TICK_FREQ, CLOCK_MAX_FRAMES);

    while (pmMainLoop()) {
        uint16_t kd, kh;
        elapsed = clock60_step(&clk, tickGetCount());
        scanKeys();
        kd = (uint16_t)keysDown();
        kh = (uint16_t)keysHeld();
        in.keys_held = kh;
        in.touch = touchRead(&tp) ? 1 : 0;
        in.tx = (int)tp.px;
        in.ty = (int)tp.py;

        for (tick = 0; tick < elapsed; tick++) {
            in.keys_down = (tick == 0) ? kd : 0;
            in.touch_down = (tick == 0 && (kd & KEY_TOUCH)) ? 1 : 0;
            game_data.rng ^= seed_from_system(kh, frame_count);
            if (game_data.rng == 0) game_data.rng = 0x4200C0DEu;
            frame_count++;
            game_update(&game_data, &in);

            if (game_data.save_request) {
                int ok;
                if (game_data.save_available) ok = save_write_file(&game_data);
                else ok = 0;
                game_save_done(&game_data, ok, game_data.save_manual);
            }
            if (((game_data.flags & F_SOUND) ? 1 : 0) != last_sound_on) {
                last_sound_on = (game_data.flags & F_SOUND) ? 1 : 0;
                voices_stop_all();
                j_f = 0;
                if (last_sound_on) soundEnable(); else soundDisable();
            }
            for (i = 0; i < game_data.sfx_n; i++) handle_sfx(&game_data, game_data.sfx[i]);
            if (game_data.sfx_n > 0) game_data.sfx_n = 0;
            voices_update();
        }

        /* top screen: REAL GX hardware 3D world (+ textured HUD overlay) while
         * playing; title / cutscenes / credits keep the 2D bitmap artwork. */
        if (game_data.state == ST_PLAY && !game_data.cs.active && game_data.bot_mode != BOT_CREDITS) {
            game_render_bottom(&game_data, (uint16_t *)bot_fb);
            DC_FlushRange(bot_fb, FB_BYTES);
            if (!in3d) { gx3d_enter(); in3d = 1; }
            gx3d_render(&game_data);            /* builds the 3D frame + HUD, requests swap (glFlush) */
            swiWaitForVBlank();                 /* swap happens here */
            dmaCopyWords(3, bot_fb, BG_GFX_SUB, FB_BYTES);
        } else {
            if (in3d) { gx3d_leave(); in3d = 0; }
            game_render_top(&game_data, (uint16_t *)top_fb);
            game_render_bottom(&game_data, (uint16_t *)bot_fb);
            DC_FlushRange(top_fb, FB_BYTES);
            DC_FlushRange(bot_fb, FB_BYTES);
            swiWaitForVBlank();
            dmaCopyWords(3, top_fb, BG_GFX, FB_BYTES);
            dmaCopyWords(3, bot_fb, BG_GFX_SUB, FB_BYTES);
        }
    }

    if (game_data.save_available && (game_data.save_dirty || game_data.save_request))
        (void)save_write_file(&game_data);
    voices_stop_all();
    soundDisable();
    return 0;
}

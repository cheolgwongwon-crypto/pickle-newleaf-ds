/*
 * clock60.h - BUG CSI DS real-time 60 Hz catch-up clock (inherited from TREVOR PET DS v1.2.0)
 *
 * Same proven scheme as TREVOR BEAT DS v1.1.1.  libnds v2 / calico owns
 * hardware timers 2 and 3, so this code never touches a timer register: it
 * reads calico's monotonic tick counter (tickInit() / tickGetCount(),
 * TICK_FREQ = SYSTEM_CLOCK / 64 = 523,655 Hz) and converts the real time
 * elapsed between two rendered frames into whole DS VBlank frames
 * (LCD refresh = 59.8261 Hz) with a Q8 fixed-point accumulator.
 *
 * A slow software-rendered frame that took 2-3 VBlanks makes game_update()
 * run 2-3 times (bounded by max_frames, default 4) so pet ageing, hunger
 * decay, sleep recovery and the 20 s mini-game timers all follow real
 * wall-clock time even when the ARM9 render FPS drops.  A lid-sleep sized
 * gap is clamped so the game never bursts or freezes.
 *
 * Pure integer C99 (no libnds dependency) so the host preview/test tool
 * exercises exactly the same math as the ROM.
 */
#ifndef TREVOR_CLOCK60_H
#define TREVOR_CLOCK60_H

#include <stdint.h>

#define CLOCK60_VBLANK_HZ_X10000 598261ULL   /* DS LCD refresh: 59.8261 Hz */
#define CLOCK60_MAX_FRAMES 4                 /* catch-up cap per rendered frame */
/* calico tick counter: SYSTEM_CLOCK 33,513,982 Hz / 64 = 523,655 Hz
 * (the same value libnds v2 exposes as TICK_FREQ = SYSTEM_CLOCK / 64) */
#define CLOCK60_SYSTEM_CLOCK 0x1FF61FEu
#define CLOCK60_TICK_FREQ (CLOCK60_SYSTEM_CLOCK / 64u)

/* ticks per VBlank in Q8 fixed point: floor(freq * 256 / 59.8261) */
static inline uint32_t clock60_vb_ticks_q8(uint32_t tick_freq)
{
    return (uint32_t)(((uint64_t)tick_freq * 256ULL * 10000ULL +
                       CLOCK60_VBLANK_HZ_X10000 / 2ULL) / CLOCK60_VBLANK_HZ_X10000);
}

/* largest tick delta accepted from one loop (max_frames VBlanks) */
static inline uint32_t clock60_max_ticks(uint32_t tick_freq, int max_frames)
{
    if (max_frames < 1) max_frames = 1;
    return (uint32_t)(((uint64_t)tick_freq * (uint64_t)max_frames * 10000ULL +
                       CLOCK60_VBLANK_HZ_X10000 / 2ULL) / CLOCK60_VBLANK_HZ_X10000);
}

typedef struct {
    uint64_t last;       /* last tickGetCount() value */
    uint32_t frac;       /* Q8 fractional frame remainder */
    uint32_t vb_q8;      /* ticks per VBlank in Q8 */
    uint32_t max_ticks;  /* clamp for lid sleep / long stalls */
    int max_frames;      /* 1..max_frames ticks returned per call */
} Clock60;

static inline void clock60_init(Clock60 *c, uint64_t now, uint32_t tick_freq, int max_frames)
{
    if (max_frames < 1) max_frames = 1;
    c->last = now;
    c->frac = 0;
    c->vb_q8 = clock60_vb_ticks_q8(tick_freq);
    c->max_frames = max_frames;
    c->max_ticks = clock60_max_ticks(tick_freq, max_frames);
}

/* Feed the current tick count; returns how many 60 Hz ticks to run (1..max). */
static inline int clock60_step(Clock60 *c, uint64_t now)
{
    uint64_t dt = now - c->last;
    uint32_t acc, elapsed;

    c->last = now;
    if (dt > (uint64_t)c->max_ticks) dt = (uint64_t)c->max_ticks;
    acc = c->frac + (uint32_t)dt * 256u;
    elapsed = acc / c->vb_q8;
    c->frac = acc - elapsed * c->vb_q8;
    if (elapsed < 1u) elapsed = 1u;
    if (elapsed > (uint32_t)c->max_frames) elapsed = (uint32_t)c->max_frames;
    return (int)elapsed;
}

#endif /* TREVOR_CLOCK60_H */

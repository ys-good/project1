#ifndef GAME_TIMER_H
#define GAME_TIMER_H

#include <stdint.h>

/*
 * 单线程共用的时间基准 + 每个功能独立的计时器。
 * 时间单位统一为毫秒。
 *
 * 用法（默认时间参数见 game_config.h）：
 *   #include "game_timer.h"
 *   #include "game_config.h"
 *   GameTimer card_timer;
 *   uint64_t now = get_time_ms();
 *   timer_start(&card_timer, now, GAME_CARD_COOLDOWN_MS);
 *   主循环里传入同一个 now 调用 timer_check()/timer_repeat()。
 */
typedef struct
{
    uint64_t start_time;    /* 本轮计时开始时刻 */
    uint64_t interval;      /* 时间间隔，单位毫秒 */
    int active;             /* 0 停止，1 运行 */
} GameTimer;

/* 获取当前单调递增时间，单位毫秒 */1
uint64_t get_time_ms(void);

/* 启动或重新启动单次/周期计时器 */
void timer_start(GameTimer *timer, uint64_t now, uint64_t interval);

/* 单次计时：到时间返回 1 并自动停止，其余情况返回 0 */
int timer_check(GameTimer *timer, uint64_t now);

/* 周期计时：到时间返回 1 并进入下一周期，其余情况返回 0 */
int timer_repeat(GameTimer *timer, uint64_t now);

/* 获取距离本轮到期的剩余毫秒数，未启动或已到期返回 0 */
uint64_t timer_remaining(const GameTimer *timer, uint64_t now);

/* 停止计时器 */
void timer_stop(GameTimer *timer);

#endif

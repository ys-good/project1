#define _POSIX_C_SOURCE 200809L

#include <stddef.h>
#include <time.h>
#include "game_timer.h"

uint64_t get_time_ms(void)
{
    struct timespec ts;

    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0)
    {
        return 0;
    }

    return (uint64_t)ts.tv_sec * 1000u
           + (uint64_t)ts.tv_nsec / 1000000u;
}

void timer_start(GameTimer *timer, uint64_t now, uint64_t interval)
{
    if (timer == NULL)
    {
        return;
    }

    timer->start_time = now;
    timer->interval = interval;
    timer->active = 1;
}

int timer_check(GameTimer *timer, uint64_t now)
{
    if (timer == NULL || timer->active == 0)
    {
        return 0;
    }

    if (now - timer->start_time >= timer->interval)
    {
        timer->active = 0;
        return 1;
    }

    return 0;
}

int timer_repeat(GameTimer *timer, uint64_t now)
{
    uint64_t elapsed;

    if (timer == NULL || timer->active == 0 || timer->interval == 0)
    {
        return 0;
    }

    elapsed = now - timer->start_time;
    if (elapsed >= timer->interval)
    {
        timer->start_time +=
            (elapsed / timer->interval) * timer->interval;
        return 1;
    }

    return 0;
}

uint64_t timer_remaining(const GameTimer *timer, uint64_t now)
{
    uint64_t elapsed;

    if (timer == NULL || timer->active == 0)
    {
        return 0;
    }

    elapsed = now - timer->start_time;
    if (elapsed >= timer->interval)
    {
        return 0;
    }

    return timer->interval - elapsed;
}

void timer_stop(GameTimer *timer)
{
    if (timer == NULL)
    {
        return;
    }

    timer->active = 0;
}

#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "sun.h"
#include "game_config.h"
#include "game_timer.h"
#include "lcd.h"

#define SUN_IMAGE "yangguang.bmp"
#define SUN_MIN_X 160   // 避开左上角的阳光计数和卡片
#define SUN_START_Y 100
#define SUN_MIN_Y 200
#define SUN_MAX_Y 350
// 左上角阳光计数器上方的图标中心，单位为像素。
#define SUN_COLLECT_CENTER_X 44
#define SUN_COLLECT_CENTER_Y 38

static Sun sun;
static GameTimer spawn_timer;
static int sun_width, sun_height;

// 只读取 BMP 头部的宽高，保证整张图都在屏幕内。
static int read_sun_bounds(void)
{
    FILE *fp = fopen(SUN_IMAGE, "rb");
    if(fp == NULL)
    {
        perror(SUN_IMAGE);
        return -1;
    }

    int32_t width, height;
    int ok = fgetc(fp) == 'B' && fgetc(fp) == 'M' &&
             fseek(fp, 18, SEEK_SET) == 0 &&
             fread(&width, sizeof(width), 1, fp) == 1 &&
             fread(&height, sizeof(height), 1, fp) == 1;
    fclose(fp);

    if(!ok || width <= 0 || width > LCD_WIDTH - SUN_MIN_X ||
       height == 0 || height < -(LCD_HEIGHT - SUN_MIN_Y) ||
       height > LCD_HEIGHT - SUN_MIN_Y)
    {
        fprintf(stderr, "%s 图片格式或尺寸不适合阳光下落区域\n", SUN_IMAGE);
        return -1;
    }

    sun_width = width;
    sun_height = abs(height);
    return 0;
}

void sun_init(void)
{
    sun.state = SUN_NONE;
    timer_stop(&spawn_timer);
    if(read_sun_bounds() != 0)
        return;

    uint64_t now = get_time_ms();
    srand((unsigned int)time(NULL) ^ (unsigned int)now);
    timer_start(&spawn_timer, now, GAME_SUN_FIRST_SPAWN_DELAY_MS);
}

// 每次生成时只随机一次，之后保持横坐标不变。
static void sun_create(uint64_t now)
{
    int max_x = LCD_WIDTH - sun_width;
    int max_y = LCD_HEIGHT - sun_height;
    if(max_y > SUN_MAX_Y)
        max_y = SUN_MAX_Y;

    sun.x = SUN_MIN_X + rand() % (max_x - SUN_MIN_X + 1);
    sun.y = SUN_START_Y;
    sun.target_y = SUN_MIN_Y + rand() % (max_y - SUN_MIN_Y + 1);
    sun.state = SUN_FALLING;
    sun.born_time = now;
}

// 收集和自然过期共用同一个再生成计时器。
static void sun_remove(uint64_t now)
{
    sun.state = SUN_NONE;
    timer_start(&spawn_timer, now, GAME_SUN_SPAWN_INTERVAL_MS);
}

void sun_collect(int x, int y, uint64_t now)
{
    if(sun.state != SUN_FALLING && sun.state != SUN_STAY)
        return;
    if(now < sun.born_time || now - sun.born_time >= GAME_SUN_LIFETIME_MS)
        return;

    if(x < sun.x || x >= sun.x + sun_width ||
       y < sun.y || y >= sun.y + sun_height)
        return;

    sun.start_x = sun.x;
    sun.start_y = sun.y;
    sun.collect_time = now;
    sun.state = SUN_COLLECTING;
}

static SunUpdateResult sun_fly(uint64_t now)
{
    if(now < sun.collect_time)
        return SUN_UNCHANGED;

    uint64_t elapsed = now - sun.collect_time;
    uint64_t duration = GAME_SUN_COLLECT_DURATION_MS;
    if(elapsed >= duration)
    {
        sun_remove(now);
        return SUN_COLLECTED;
    }

    int target_x = SUN_COLLECT_CENTER_X - sun_width / 2;
    int target_y = SUN_COLLECT_CENTER_Y - sun_height / 2;
    if(target_x < 0) target_x = 0;
    if(target_y < 0) target_y = 0;

    // 剩余距离与剩余时间的平方成正比，先快后慢，逐渐靠近图标。
    uint64_t remaining = duration - elapsed;
    uint64_t weight = remaining * remaining;
    uint64_t total = duration * duration;
    int x = target_x + (int)((sun.start_x - target_x) * weight / total);
    int y = target_y + (int)((sun.start_y - target_y) * weight / total);
    if(x == sun.x && y == sun.y)
        return SUN_UNCHANGED;
    sun.x = x;
    sun.y = y;
    return SUN_CHANGED;
}

SunUpdateResult sun_update(uint64_t now)
{
    if(sun.state == SUN_NONE)
    {
        if(!timer_check(&spawn_timer, now))
            return SUN_UNCHANGED;
        sun_create(now);
        return SUN_CHANGED;
    }

    // 已点中的阳光即使超过自然存活时间，也要完成飞行并结算。
    if(sun.state == SUN_COLLECTING)
        return sun_fly(now);

    if(now < sun.born_time)
        return SUN_UNCHANGED;

    uint64_t elapsed = now - sun.born_time;
    // 存活时间包含下落和停留。消失后再开始等待下一次生成。
    if(elapsed >= GAME_SUN_LIFETIME_MS)
    {
        sun_remove(now);
        return SUN_CHANGED;
    }
    if(sun.state == SUN_STAY)
        return SUN_UNCHANGED;

    // 按已过去的完整时间段计算位移，绘制慢一帧也不会累积延迟。
    elapsed -= elapsed % GAME_SUN_FALL_INTERVAL_MS;
    uint64_t distance = elapsed * GAME_SUN_FALL_SPEED_PX_PER_SEC / 1000u;
    if(distance >= (uint64_t)(sun.target_y - SUN_START_Y))
    {
        sun.y = sun.target_y;
        sun.state = SUN_STAY;
        return SUN_CHANGED;
    }

    int y = SUN_START_Y + (int)distance;
    if(y == sun.y)
        return SUN_UNCHANGED;
    sun.y = y;
    return SUN_CHANGED;
}

void sun_draw(void)
{
    if(sun.state != SUN_NONE)
        display_bmp_white(sun.x, sun.y, SUN_IMAGE);
}

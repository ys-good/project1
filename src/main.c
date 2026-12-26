#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "game_config.h"
#include "game_strategy.h"
#include "game_timer.h"
#include "lcd.h"
#include "event.h"
#include "sun.h"
#include "zombie.h"
#include "touch_convert.h"
#include "start_menu.h"
#include "zombie.h"

#define PLANT_W 80
#define PLANT_H 80
#define TAP_TOLERANCE 15  // 允许手指轻点时有少量偏移，单位为屏幕像素

// 草坪九个格子的左右边界，使用 800×480 显示屏坐标
const int grass_x[10] = {32, 120, 190, 280, 360, 435, 524, 594, 680, 780};
int grass[9] = {0};    // 0 空地，1 已种植
int sun_num = 100;     // 当前阳光数量
struct event sun_tap = {OTH, -1, -1};  // 主线程提交轻点，显示线程处理一次
int func_flag = 1;      // 1 运行，0 退出
pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

// 在格子 cell 中央画出豌豆射手。只由显示线程调用。
static void draw_plant_image(int cell)
{
    int x = (grass_x[cell] + grass_x[cell + 1]) / 2;
    int y = (212 + 298) / 2;
    display_bmp_white(x - PLANT_W / 2, y - PLANT_H / 2, "wandou1.bmp");
}

// 画顶部的阳光数量。该区域属于静态底图的一部分。
static void draw_sun_value(int sun)
{
    display_square(20, 75, 3 * W, H, 0xE8E4A7);
    display_num_3(20, 75, sun, 0x000000);
}

// 植物死亡后，底图里仍然留着旧植物，必须从背景重新合成一张底图。
static void rebuild_base_layer(const int state[9], int sun)
{
    int i;

    display_bmp(0, 0, "background1.bmp");
    display_bmp_white(85, 2, "kapian_wandou.bmp");
    draw_sun_value(sun);

    for(i = 0; i < 9; i++)
    {
        if(state[i] > 0)
            draw_plant_image(i);
    }
}

// 显示线程独占画布和 LCD，主线程只更新共享数据。
void *display_task(void *arg)
{
    (void)arg;
    int drawn[9] = {0};
    int last_sun = -1;

    buffer_enable();
    if(zombie_init() != 0)
        fprintf(stderr, "僵尸素材加载失败，本局不生成僵尸\n");
    sun_init();
    if(zombie_init() != 0)
        fprintf(stderr, "僵尸素材加载失败\n");

    while(1)
    {
        int state[9];
        int collected = 0;
        int zombie_changed = 0;

        pthread_mutex_lock(&lock);
        int running = func_flag;
        uint64_t now = get_time_ms();
        int collected = 0;
        // 先按当前画面判断是否点中，再更新下落位置。
        if(sun_tap.x >= 0)
        {
            sun_collect(sun_tap.x, sun_tap.y, now);
            sun_tap.x = -1;
        }
        int sun = sun_num;
        for(int i = 0; i < 9; i++)
            state[i] = grass[i];
        pthread_mutex_unlock(&lock);

        if(sun < 0) sun = 0;
        if(sun > 999) sun = 999;
        int base_changed = (sun != last_sun);
        int plant_removed = 0;
        for(int i = 0; i < 9; i++)
            if(state[i] && !drawn[i])
                base_changed = 1;

        int sun_changed = sun_update(now);
        if(base_changed || sun_changed || collected)
        {
            // 恢复底图，擦掉上一帧的阳光。
            buffer_clear();
            if(sun != last_sun)
            {
                display_square(20, 75, 3 * W, H, 0xE8E4A7);
                display_num_3(20, 75, sun, 0x000000);
                last_sun = sun;
            }


            //卡片拖拽
            for(int i = 0; i < 9; i++)
            {
                if(!state[i] || drawn[i])
                    continue;

                int x = (grass_x[i] + grass_x[i+1]) / 2;
                int y = (212 + 298) / 2;
                display_bmp_white(x - PLANT_W/2, y - PLANT_H/2, "wandou1.bmp");
                drawn[i] = 1;
            }
            // 落下的阳光只画在当前帧，不能保存到底图里。
            if(base_changed)
                buffer_save();
            sun_draw();
            buffer_show();
        }

        if(!running)
            break;
        usleep(GAME_SCREEN_REFRESH_INTERVAL_MS * 1000u);
    }

    buffer_disable();
    return NULL;
}

int main(void)
{
    // 1、初始化显示屏和触摸屏
    if(lcd_init() == -1)
        return -1;
    if(event_init() == -1)
    {
        lcd_end();
        return -1;
    }

    // 2、显示开始界面，等待玩家点击“开始冒险模式”
    //    其他区域会显示引导页；触摸读取失败则退出
    if(start_menu_run() == -1)
    {
        lcd_end();
        event_end();
        return -1;
    }

    // 3、创建显示线程，主线程继续处理触摸
    pthread_t t1;
    if(pthread_create(&t1, NULL, display_task, NULL) != 0)
    {
        fprintf(stderr, "显示线程创建失败\n");
        goto END;
    }

    // 4、轻点收集阳光，从卡片拖到草坪种植植物
    while(1)
    {
        struct event p1, p2;
        get_touch(&p1, &p2);
        if(p1.x == -1 && p1.y == -1 && p2.x == -1 && p2.y == -1)
            break;

        p1 = touch_convert(p1);
        p2 = touch_convert(p2);

        if(p1.x >= 0 && p1.y >= 0 && p2.x >= 0 && p2.y >= 0 &&
           abs(p2.x - p1.x) <= TAP_TOLERANCE &&
           abs(p2.y - p1.y) <= TAP_TOLERANCE)
        {
            pthread_mutex_lock(&lock);
            sun_tap = p1;
            pthread_mutex_unlock(&lock);
            continue;
        }

        // 必须从卡片内按下，在草坪内抬起
        if(p1.x < 85 || p1.x >= 148 || p1.y < 2 || p1.y >= 97)
            continue;
        if(p2.x < grass_x[0] || p2.x >= grass_x[9] || p2.y < 212 || p2.y >= 298)
            continue;

        for(int i = 0; i < 9; i++)
        {
            if(p2.x >= grass_x[i+1])
                continue;

            pthread_mutex_lock(&lock);
            if(grass[i] == 0)
                grass[i] = 1;
            pthread_mutex_unlock(&lock);
            break;
        }

    }

    // 5、先等待显示线程结束，再关闭设备
    pthread_mutex_lock(&lock);
    func_flag = 0;
    pthread_mutex_unlock(&lock);
    pthread_join(t1, NULL);

END:
    pthread_mutex_destroy(&lock);
    lcd_end();
    event_end();
    return -1;
}

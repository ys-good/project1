#include <pthread.h>
#include <stdio.h>
#include <unistd.h>
#include "game_config.h"
#include "lcd.h"
#include "event.h"
#include "touch_convert.h"

#define PLANT_W 80
#define PLANT_H 80

// 草坪九个格子的左右边界，使用 800×480 显示屏坐标
static const int grass_x[10] = {32, 120, 190, 280, 360, 435, 524, 594, 680, 780};
static int grass[9] = {0};    // 0 空地，1 已种植
static int sun_num = 100;     // 当前阳光数量
static int func_flag = 1;     // 1 运行，0 退出
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

// 显示线程独立刷新，所有 LCD 绘制都在这里完成
static void *display_task(void *arg)
{
    (void)arg;
    int display_flag = 0;     // 0 初始化界面，1 游戏运行
    int drawn[9] = {0};       // 记录已经画过的植物
    int state[9];
    int last_sun = -1;        // 首次进入游戏时绘制阳光数量

    while(1)
    {
        switch(display_flag)
        {
            case 0:
                display_bmp(0, 0, "background1.bmp");
                display_bmp_white(85, 2, "kapian_wandou.bmp");
                display_flag = 1;
                continue;

            case 1:
            {
                // 只在复制共享数据时持锁，绘图期间仍可接收触摸
                pthread_mutex_lock(&lock);
                int running = func_flag;
                int sun = sun_num;
                for(int i = 0; i < 9; i++)
                    state[i] = grass[i];
                pthread_mutex_unlock(&lock);

                // 显示阳光值，只限制三位数的显示范围，不改变实际阳光数量
                if(sun < 0) sun = 0;
                if(sun > 999) sun = 999;
                if(sun != last_sun)
                {
                    // 清除旧数字，再在阳光图标下方绘制新数字
                    display_square(20, 75, 3 * W, H, 0xE8E4A7);
                    display_num_3(20, 75, sun, 0x000000);
                    last_sun = sun;
                }

                // 显示种植的植物
                for(int i = 0; i < 9; i++)
                {
                    if(state[i] == 0 || drawn[i])
                        continue;

                    int x = (grass_x[i] + grass_x[i+1]) / 2;
                    int y = (212 + 298) / 2;
                    display_bmp_white(x - PLANT_W/2, y - PLANT_H/2, "wandou1.bmp");
                    drawn[i] = 1;
                }
                // 退出前画完最后一次触摸提交的植物
                if(!running)
                  return NULL;
                break;
            }
        }

        usleep(GAME_SCREEN_REFRESH_INTERVAL_MS * 1000u);
    }
}

int main(void)
{
    // 1、初始化显示屏和触摸屏
    if(lcd_init() == -1 || event_init() == -1)  // 任一初始化失败
    {
        return -1;      // 结束程序
    }

    // 2、创建显示线程，主线程继续处理触摸
    pthread_t t1;
    if(pthread_create(&t1, NULL, display_task, NULL) != 0)
    {
        fprintf(stderr, "显示线程创建失败\n");
        goto END;
    }

    // 3、等待手指抬起，判断落点并更新种植状态
    while(1)
    {
        //植物种植
        struct event p1, p2;
        get_touch(&p1, &p2);
        if(p1.x == -1 && p1.y == -1 && p2.x == -1 && p2.y == -1)
            break;

        p1 = touch_convert(p1);
        p2 = touch_convert(p2);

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

    // 4、先等待显示线程结束，再关闭设备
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

#include <stdio.h>
#include <pthread.h>    //  线程 依赖的头文件
#include "lcd.h"        //  使用到 显示屏 相关函数需要包含对应头文件
#include "event.h"      //  使用到 触摸屏 相关函数需要包含对应头文件
#include "gy39.h" 
#include "cgq.h"
#include "pwm.h"
#include "touch_convert.h"

// 草坪九个格子的左右边界，使用 800×480 显示屏坐标
static const int grass_x[10] = {32, 120, 190, 280, 360, 435, 524, 594, 680, 780};
static int plant_w, plant_h;
static int func_flag = 1;
static int display_flag = 0;
static int grass[9] = {0};    // 0 空地，1 等待绘制，2 已种植
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t changed = PTHREAD_COND_INITIALIZER;

// 读取 BMP 的实际宽高，只用于居中，不缩放图片
static int read_plant_size(void)
{
    FILE *fp = fopen("wandou1.bmp", "rb");
    if(fp == NULL)
        return -1;

    int ok = fseek(fp, 18, SEEK_SET) == 0 &&
             fread(&plant_w, sizeof(plant_w), 1, fp) == 1 &&
             fread(&plant_h, sizeof(plant_h), 1, fp) == 1;
    fclose(fp);

    if(!ok || plant_w <= 0 || plant_w > 800 ||
       plant_h == 0 || plant_h < -480 || plant_h > 480)
        return -1;
    if(plant_h < 0)
        plant_h = -plant_h;
    return 0;
}

// 显示线程：有新植物时才刷新对应格子
void *display_task(void *arg)
{
    (void)arg;
    pthread_mutex_lock(&lock);
    while(func_flag || display_flag)
    {
        while(func_flag && !display_flag)
            pthread_cond_wait(&changed, &lock);

        display_flag = 0;
        for(int i = 0; i < 9; i++)
        {
            if(grass[i] != 1)
                continue;

            int x = (grass_x[i] + grass_x[i+1]) / 2;
            int y = (212 + 298) / 2;
            display_bmp_white(x - plant_w/2, y - plant_h/2, "wandou1.bmp");
            grass[i] = 2;
        }
    }
    pthread_mutex_unlock(&lock);
    return NULL;
}

int main()
{
    // 1、初始化显示屏和触摸屏
    if(lcd_init() == -1)
        return -1;
    if(event_init() == -1)
    {
        lcd_end();
        return -1;
    }

    // 2.1 显示草坪背景和阳光右侧的卡片
    pthread_t t2;
    if(read_plant_size() == -1)
    {
        fprintf(stderr, "无法读取 wandou1.bmp 的尺寸\n");
        goto END;
    }
    display_bmp(0, 0, "background1.bmp");
    display_bmp_white(85, 2, "kapian1.bmp");

    // 2.2 只启动显示线程，当前不需要采集传感器数据
    if(pthread_create(&t2, NULL, display_task, NULL) != 0)
    {
        fprintf(stderr, "显示线程创建失败\n");
        goto END;
    }

    // 2.3 主线程读取按下和抬起坐标，转换为显示屏坐标
    while(1)
    {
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
            if(p2.x >= grass_x[i] && p2.x < grass_x[i+1])
            {
                pthread_mutex_lock(&lock);
                if(grass[i] == 0)
                {
                    grass[i] = 1;
                    display_flag = 1;
                    pthread_cond_signal(&changed);
                }
                pthread_mutex_unlock(&lock);
                break;
            }
        }
    }

    // 3、等待显示线程结束再关闭设备
    pthread_mutex_lock(&lock);
    func_flag = 0;
    pthread_cond_signal(&changed);
    pthread_mutex_unlock(&lock);
    pthread_join(t2, NULL);

END:
    lcd_end();
    event_end();
    return -1;
}

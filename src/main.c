#include <stdio.h>
#include "lcd.h"
#include "event.h"
#include "touch_convert.h"

// 草坪九个格子的左右边界，使用 800×480 显示屏坐标
static const int grass_x[10] = {32, 120, 190, 280, 360, 435, 524, 594, 680, 780};
static int plant_w, plant_h;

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

int main(void)
{
    int grass[9] = {0};    // 0 空地，1 已种植

    // 1、初始化显示屏和触摸屏
    if(lcd_init() == -1)
        return -1;
    if(event_init() == -1)
    {
        lcd_end();
        return -1;
    }

    // 2、显示草坪背景和阳光右侧的卡片
    if(read_plant_size() == -1)
    {
        fprintf(stderr, "无法读取 wandou1.bmp 的尺寸\n");
        goto END;
    }
    display_bmp(0, 0, "background1.bmp");
    display_bmp_white(85, 2, "kapian_wandou.bmp");

    // 3、每次手指抬起后，判断落点并直接绘制植物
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
            if(p2.x >= grass_x[i+1])
                continue;
            if(grass[i])
                break;

            int x = (grass_x[i] + grass_x[i+1]) / 2;
            int y = (212 + 298) / 2;
            display_bmp_white(x - plant_w/2, y - plant_h/2, "wandou1.bmp");
            grass[i] = 1;
            break;
        }
    }

END:
    lcd_end();
    event_end();
    return -1;
}

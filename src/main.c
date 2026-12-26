#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "lcd.h"
#include "event.h"
#include "touch_convert.h"
#include "game_timer.h"
#include "game_config.h"
#include "zombie.h"

#define ASSET_DIR "/IOT/dy/"
#define BACKGROUND_PATH ASSET_DIR "background1.bmp"
#define CARD_PATH ASSET_DIR "kapian_wandou.bmp"
#define PLANT_PATH ASSET_DIR "wandou1.bmp"

// 草坪九个格子的左右边界，使用 800×480 显示屏坐标
static const int grass_x[10] = {32, 120, 190, 280, 360, 435, 524, 594, 680, 780};
static int plant_w, plant_h;
static int base_layer[GAME_SCREEN_WIDTH * GAME_SCREEN_HEIGHT];
static int canvas[GAME_SCREEN_WIDTH * GAME_SCREEN_HEIGHT];

// 读取 BMP 的实际宽高，只用于居中，不缩放图片
static int read_plant_size(void)
{
    FILE *fp = fopen(PLANT_PATH, "rb");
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

// 把刚画好的植物区域从帧缓冲同步到静态底图，后续画僵尸时不会留下拖影
static void copy_rect_to_base(int x0, int y0, int w, int h)
{
    int *fb = lcd_get_framebuffer();
    int y;

    if(fb == NULL || w <= 0 || h <= 0)
        return;

    if(x0 < 0)
    {
        w += x0;
        x0 = 0;
    }
    if(y0 < 0)
    {
        h += y0;
        y0 = 0;
    }
    if(x0 + w > (int)GAME_SCREEN_WIDTH)
        w = (int)GAME_SCREEN_WIDTH - x0;
    if(y0 + h > (int)GAME_SCREEN_HEIGHT)
        h = (int)GAME_SCREEN_HEIGHT - y0;
    if(w <= 0 || h <= 0)
        return;

    for(y = 0; y < h; y++)
    {
        int offset = (y0 + y) * (int)GAME_SCREEN_WIDTH + x0;
        memcpy(&base_layer[offset], &fb[offset], (size_t)w * sizeof(int));
    }
}

// 底图 + 当前所有僵尸合成一帧，再一次性写入帧缓冲
static void render_frame(void)
{
    int *fb = lcd_get_framebuffer();
    if(fb == NULL)
        return;

    memcpy(canvas, base_layer, sizeof(canvas));
    zombie_draw(canvas);
    memcpy(fb, canvas, sizeof(canvas));
}

int main(void)
{
    int grass[9] = {0};    // 0 空地，1 已种植
    int planted_count = 0;
    int pending_render = 0;
    GameTimer refresh_timer;

    // 1、初始化显示屏、触摸屏和僵尸三帧素材
    if(lcd_init() == -1)
        return -1;
    if(event_init() == -1)
    {
        lcd_end();
        return -1;
    }
    if(zombie_init() == -1)
    {
        fprintf(stderr, "僵尸素材加载失败\n");
        goto END;
    }

    // 2、显示草坪背景和阳光右侧的卡片
    if(read_plant_size() == -1)
    {
        fprintf(stderr, "无法读取 %s 的尺寸\n", PLANT_PATH);
        goto END;
    }
    display_bmp(0, 0, BACKGROUND_PATH);
    display_bmp_white(85, 2, CARD_PATH);

    int *fb = lcd_get_framebuffer();
    if(fb == NULL)
        goto END;
    memcpy(base_layer, fb, sizeof(base_layer));

    // 3、主循环：触摸、僵尸生成/移动/换帧和刷新都靠计时器推进
    uint64_t now = get_time_ms();
    timer_start(&refresh_timer, now, GAME_SCREEN_REFRESH_INTERVAL_MS);

    while(1)
    {
        struct event p1, p2;
        int touch;

        now = get_time_ms();
        touch = event_poll(&p1, &p2);
        if(touch < 0)
            break;

        // 维持原来的操作：从卡片按下，拖到草坪格子后抬起
        if(touch > 0)
        {
            p1 = touch_convert(p1);
            p2 = touch_convert(p2);

            if(p1.x >= 85 && p1.x < 148 && p1.y >= 2 && p1.y < 97 &&
               p2.x >= grass_x[0] && p2.x < grass_x[9] &&
               p2.y >= 212 && p2.y < 298)
            {
                for(int i = 0; i < 9; i++)
                {
                    if(p2.x >= grass_x[i+1])
                        continue;
                    if(grass[i])
                        break;

                    int x = (grass_x[i] + grass_x[i+1]) / 2;
                    int y = (212 + 298) / 2;

                    // 先把屏幕恢复为不带僵尸的底图，再画植物并同步进底图
                    memcpy(fb, base_layer, sizeof(base_layer));
                    display_bmp_white(x - plant_w/2, y - plant_h/2, PLANT_PATH);
                    copy_rect_to_base(x - plant_w/2, y - plant_h/2,
                                      plant_w, plant_h);
                    grass[i] = 1;
                    if(planted_count == 0)
                        zombie_begin(now);
                    planted_count++;
                    render_frame();
                    pending_render = 0;
                    break;
                }
            }
        }

        if(zombie_update(now))
            pending_render = 1;

        if(timer_repeat(&refresh_timer, now) && pending_render)
        {
            render_frame();
            pending_render = 0;
        }

        usleep(GAME_LOOP_SLEEP_US);
    }

END:
    lcd_end();
    event_end();
    return -1;
}

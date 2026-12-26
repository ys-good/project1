#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "game_result.h"
#include "game_config.h"
#include "lcd.h"
#include "pwm.h"
#include "zombie.h"

#define RESULT_PIXEL_COUNT (RESULT_IMAGE_WIDTH * RESULT_IMAGE_HEIGHT)

static uint32_t result_pixels[RESULT_PIXEL_COUNT];
static uint32_t result_queue[RESULT_PIXEL_COUNT];
static GameResult pending_result = GAME_RESULT_RUNNING;
static uint64_t pending_result_time;

/* 判断一个已加载像素是否属于白色/近白色背景。 */
static int result_is_background(uint32_t color)
{
    unsigned int r;
    unsigned int g;
    unsigned int b;

    if(color == 0u)
        return 0;   /* 已经标记成背景的像素 */

    r = (color >> 16) & 0xFFu;
    g = (color >> 8) & 0xFFu;
    b = color & 0xFFu;
    return r >= RESULT_WHITE_KEY_MIN &&
           g >= RESULT_WHITE_KEY_MIN &&
           b >= RESULT_WHITE_KEY_MIN;
}

/* 把与边缘连通的白色背景入队，并立即标记为 0，避免重复入队。 */
static void result_mark_background(uint32_t *pixels, int width, int height,
                                   int x, int y,
                                   uint32_t *queue, size_t *tail)
{
    size_t index;

    if(x < 0 || x >= width || y < 0 || y >= height)
        return;

    index = (size_t)y * (size_t)width + (size_t)x;
    if(!result_is_background(pixels[index]))
        return;

    pixels[index] = 0u;
    queue[(*tail)++] = (uint32_t)index;
}

/*
 * 按固定 800×480、24 位 BMP 读取像素，直接叠加到当前画面上。
 * 只去掉与图像边缘连通的白色背景，保留内部白色文字和亮部。
 * 文件尾部如果不够整行，缺的像素按白色处理，不再逐行报读取错误。
 */
static void draw_result_overlay(const char *path)
{
    FILE *fp = fopen(path, "rb");
    unsigned char row[RESULT_IMAGE_WIDTH * RESULT_IMAGE_BYTES_PER_PIXEL];
    int file_row;
    int x;
    int y;
    size_t head;
    size_t tail;

    if(fp == NULL)
        return;

    fseek(fp, RESULT_IMAGE_DATA_OFFSET, SEEK_SET);
    for(file_row = 0; file_row < RESULT_IMAGE_HEIGHT; file_row++)
    {
        memset(row, 0xFF, sizeof(row));
        fread(row, 1, sizeof(row), fp);

        /* BMP 行按从下到上存储，显示时要翻过来。 */
        y = RESULT_IMAGE_HEIGHT - 1 - file_row;
        for(x = 0; x < RESULT_IMAGE_WIDTH; x++)
        {
            unsigned char b = row[x * RESULT_IMAGE_BYTES_PER_PIXEL];
            unsigned char g = row[x * RESULT_IMAGE_BYTES_PER_PIXEL + 1];
            unsigned char r = row[x * RESULT_IMAGE_BYTES_PER_PIXEL + 2];

            result_pixels[(size_t)y * RESULT_IMAGE_WIDTH + x] =
                0xFF000000u | ((uint32_t)r << 16)
                | ((uint32_t)g << 8) | (uint32_t)b;
        }
    }
    fclose(fp);

    /* 从四条边开始泛洪，只把与边缘连通的白色背景标成透明。 */
    head = 0;
    tail = 0;
    for(x = 0; x < RESULT_IMAGE_WIDTH; x++)
    {
        result_mark_background(result_pixels, RESULT_IMAGE_WIDTH,
                               RESULT_IMAGE_HEIGHT, x, 0,
                               result_queue, &tail);
        result_mark_background(result_pixels, RESULT_IMAGE_WIDTH,
                               RESULT_IMAGE_HEIGHT,
                               x, RESULT_IMAGE_HEIGHT - 1,
                               result_queue, &tail);
    }
    for(y = 0; y < RESULT_IMAGE_HEIGHT; y++)
    {
        result_mark_background(result_pixels, RESULT_IMAGE_WIDTH,
                               RESULT_IMAGE_HEIGHT, 0, y,
                               result_queue, &tail);
        result_mark_background(result_pixels, RESULT_IMAGE_WIDTH,
                               RESULT_IMAGE_HEIGHT,
                               RESULT_IMAGE_WIDTH - 1, y,
                               result_queue, &tail);
    }

    while(head < tail)
    {
        uint32_t index = result_queue[head++];
        int px = (int)(index % (uint32_t)RESULT_IMAGE_WIDTH);
        int py = (int)(index / (uint32_t)RESULT_IMAGE_WIDTH);

        result_mark_background(result_pixels, RESULT_IMAGE_WIDTH,
                               RESULT_IMAGE_HEIGHT, px - 1, py,
                               result_queue, &tail);
        result_mark_background(result_pixels, RESULT_IMAGE_WIDTH,
                               RESULT_IMAGE_HEIGHT, px + 1, py,
                               result_queue, &tail);
        result_mark_background(result_pixels, RESULT_IMAGE_WIDTH,
                               RESULT_IMAGE_HEIGHT, px, py - 1,
                               result_queue, &tail);
        result_mark_background(result_pixels, RESULT_IMAGE_WIDTH,
                               RESULT_IMAGE_HEIGHT, px, py + 1,
                               result_queue, &tail);
    }

    /* 剩下的非 0 像素就是前景。 */
    for(y = 0; y < RESULT_IMAGE_HEIGHT; y++)
    {
        for(x = 0; x < RESULT_IMAGE_WIDTH; x++)
        {
            uint32_t color = result_pixels[
                (size_t)y * RESULT_IMAGE_WIDTH + x];

            if(color != 0u)
                display_point(x, y, (int)color);
        }
    }
}

/* 响 on_ms 毫秒，再静默 gap_ms 毫秒。 */
static void result_beep(unsigned int on_ms, unsigned int gap_ms)
{
    pwm_ctrl(1);
    usleep(on_ms * 1000u);
    pwm_ctrl(0);
    usleep(gap_ms * 1000u);
}

void game_result_reset(void)
{
    pending_result = GAME_RESULT_RUNNING;
    pending_result_time = 0;
}

GameResult game_result_check(int left_boundary_x, uint64_t now)
{
    if(pending_result == GAME_RESULT_RUNNING)
    {
        if(zombie_any_passed(left_boundary_x))
            pending_result = GAME_RESULT_LOSE;
        else if(zombie_all_dead())
            pending_result = GAME_RESULT_WIN;
        else
            return GAME_RESULT_RUNNING;

        pending_result_time = now;
    }

    if(now - pending_result_time < GAME_RESULT_SETTLE_DELAY_MS)
        return GAME_RESULT_RUNNING;

    return pending_result;
}

void game_result_show(GameResult result)
{
    if(result != GAME_RESULT_WIN && result != GAME_RESULT_LOSE)
        return;

    /*
     * 结果图不是整屏替换：先关掉后台画布，让 display_point 直接写当前屏幕，
     * 再把去掉白底的胜利/失败图案叠上去。
     */
    buffer_disable();
    draw_result_overlay(result == GAME_RESULT_WIN ? VICTORY_IMAGE : FAILED_IMAGE);

    if(result == GAME_RESULT_WIN)
    {
        /* di-di--- */
        result_beep(GAME_RESULT_BEEP_MS, GAME_RESULT_WIN_GAP_MS);
        result_beep(GAME_RESULT_BEEP_MS, GAME_RESULT_WIN_TAIL_MS);
    }
    else
    {
        /* di--di--di- */
        result_beep(GAME_RESULT_BEEP_MS, GAME_RESULT_LOSE_GAP_MS);
        result_beep(GAME_RESULT_BEEP_MS, GAME_RESULT_LOSE_GAP_MS);
        result_beep(GAME_RESULT_BEEP_MS, GAME_RESULT_LOSE_TAIL_MS);
    }
}

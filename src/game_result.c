#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "game_result.h"
#include "game_config.h"
#include "lcd.h"
#include "pwm.h"
#include "zombie.h"

static uint16_t result_read_le16(const unsigned char *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t result_read_le32(const unsigned char *p)
{
    return (uint32_t)p[0]
           | ((uint32_t)p[1] << 8)
           | ((uint32_t)p[2] << 16)
           | ((uint32_t)p[3] << 24);
}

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
 * 只去掉结果图外圈连着的白色背景，再叠加到当前画面。
 * 这样外部白底透明，但图案内部白色的“胜利/失败”文字和亮部仍然保留。
 * 从四条边开始做 4 邻域泛洪，只有与边缘连通的白色/近白色像素才被去掉。
 */
static int draw_result_overlay(const char *path)
{
    FILE *fp = fopen(path, "rb");
    unsigned char file_header[14];
    unsigned char info_header[40];
    uint32_t data_offset;
    int32_t raw_width;
    int32_t raw_height;
    uint16_t bpp;
    uint32_t compression;
    int width;
    int height;
    int bytes_per_pixel;
    int file_row;
    int x;
    int y;
    uint32_t row_stride;
    size_t pixel_count;
    size_t head;
    size_t tail;
    unsigned char *row = NULL;
    uint32_t *pixels = NULL;
    uint32_t *queue = NULL;

    if(fp == NULL)
    {
        perror(path);
        return -1;
    }

    if(fread(file_header, 1, sizeof(file_header), fp) != sizeof(file_header) ||
       fread(info_header, 1, sizeof(info_header), fp) != sizeof(info_header) ||
       memcmp(file_header, "BM", 2) != 0)
    {
        fprintf(stderr, "不是有效的结算图 BMP: %s\n", path);
        fclose(fp);
        return -1;
    }

    data_offset = result_read_le32(file_header + 10);
    raw_width = (int32_t)result_read_le32(info_header + 4);
    raw_height = (int32_t)result_read_le32(info_header + 8);
    bpp = result_read_le16(info_header + 14);
    compression = result_read_le32(info_header + 16);

    if(raw_width == 0 || raw_width < -1024 || raw_width > 1024 ||
       raw_height == 0 || raw_height < -1024 || raw_height > 1024 ||
       (bpp != 24 && bpp != 32) || compression != 0)
    {
        fprintf(stderr, "不支持的结算图 BMP: %s\n", path);
        fclose(fp);
        return -1;
    }

    width = raw_width < 0 ? -raw_width : raw_width;
    height = raw_height < 0 ? -raw_height : raw_height;
    bytes_per_pixel = bpp / 8;
    row_stride = ((uint32_t)width * (uint32_t)bytes_per_pixel + 3u) & ~3u;
    pixel_count = (size_t)width * (size_t)height;

    row = malloc(row_stride);
    pixels = malloc(pixel_count * sizeof(uint32_t));
    queue = malloc(pixel_count * sizeof(uint32_t));
    if(row == NULL || pixels == NULL || queue == NULL)
    {
        fprintf(stderr, "结算图内存不足: %s\n", path);
        free(row);
        free(pixels);
        free(queue);
        fclose(fp);
        return -1;
    }

    if(fseek(fp, (long)data_offset, SEEK_SET) != 0)
    {
        perror(path);
        free(row);
        free(pixels);
        free(queue);
        fclose(fp);
        return -1;
    }

    /* 按显示坐标读入整张图片，统一成 0xAARRGGBB，方便后面做连通判断。 */
    for(file_row = 0; file_row < height; file_row++)
    {
        int dest_y = raw_height > 0 ? height - 1 - file_row : file_row;

        if(fread(row, 1, row_stride, fp) != row_stride)
        {
            fprintf(stderr, "读取结算图失败: %s\n", path);
            free(row);
            free(pixels);
            free(queue);
            fclose(fp);
            return -1;
        }

        for(x = 0; x < width; x++)
        {
            const unsigned char *p = row + (size_t)x * bytes_per_pixel;
            unsigned char b = p[0];
            unsigned char g = p[1];
            unsigned char r = p[2];
            int dest_x = raw_width > 0 ? x : width - 1 - x;

            pixels[(size_t)dest_y * (size_t)width + (size_t)dest_x] =
                0xFF000000u | ((uint32_t)r << 16)
                | ((uint32_t)g << 8) | (uint32_t)b;
        }
    }

    fclose(fp);
    fp = NULL;
    free(row);
    row = NULL;

    /* 四条边上的白色像素作为泛洪起点。 */
    head = 0;
    tail = 0;
    for(x = 0; x < width; x++)
    {
        result_mark_background(pixels, width, height,
                               x, 0, queue, &tail);
        result_mark_background(pixels, width, height,
                               x, height - 1, queue, &tail);
    }
    for(y = 0; y < height; y++)
    {
        result_mark_background(pixels, width, height,
                               0, y, queue, &tail);
        result_mark_background(pixels, width, height,
                               width - 1, y, queue, &tail);
    }

    /* 只去除与边缘连通的白色，内部文字等白色区域不会被删掉。 */
    while(head < tail)
    {
        uint32_t index = queue[head++];
        int px = (int)(index % (uint32_t)width);
        int py = (int)(index / (uint32_t)width);

        result_mark_background(pixels, width, height,
                               px - 1, py, queue, &tail);
        result_mark_background(pixels, width, height,
                               px + 1, py, queue, &tail);
        result_mark_background(pixels, width, height,
                               px, py - 1, queue, &tail);
        result_mark_background(pixels, width, height,
                               px, py + 1, queue, &tail);
    }

    /* 剩下的非 0 像素就是前景，直接写到当前帧缓冲。 */
    for(y = 0; y < height; y++)
    {
        for(x = 0; x < width; x++)
        {
            uint32_t color = pixels[(size_t)y * (size_t)width + (size_t)x];

            if(color != 0u)
                display_point(x, y, (int)color);
        }
    }

    free(pixels);
    free(queue);
    return 0;
}

/* 响 on_ms 毫秒，再静默 gap_ms 毫秒。 */
static void result_beep(unsigned int on_ms, unsigned int gap_ms)
{
    pwm_ctrl(1);
    usleep(on_ms * 1000u);
    pwm_ctrl(0);
    usleep(gap_ms * 1000u);
}

GameResult game_result_check(int left_boundary_x)
{
    if(zombie_any_passed(left_boundary_x))
        return GAME_RESULT_LOSE;
    if(zombie_all_dead())
        return GAME_RESULT_WIN;
    return GAME_RESULT_RUNNING;
}

void game_result_show(GameResult result)
{
    if(result != GAME_RESULT_WIN && result != GAME_RESULT_LOSE)
        return;

    /*
     * 结果图不是整屏替换：先关掉后台画布，让 display_point 直接写当前屏幕，
     * 再跳过白色背景，只把胜利/失败图案和文字叠上去。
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

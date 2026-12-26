#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game_config.h"
#include "game_strategy.h"
#include "game_timer.h"
#include "lcd.h"
#include "pea.h"
#include "zombie.h"

typedef struct
{
    int width;
    int height;
    uint32_t *pixels;       /* 0 表示透明，其余为 0xAARRGGBB */
} PeaImage;

typedef struct
{
    int active;
    int start_x;            /* 出膛位置，用于按经过时间计算当前位置 */
    int x;                  /* 当前图片左上角横坐标 */
    int y;
    uint64_t start_time;
} PeaBullet;

static PeaImage pea_image;
static PeaBullet bullets[PEA_MAX_BULLETS];
static GameTimer shoot_timers[PEA_MAX_PLANTS];
static int plant_active[PEA_MAX_PLANTS];
static GameTimer move_timer;
static int pea_ready;

static uint32_t pea_read_le32(const unsigned char *p)
{
    return (uint32_t)p[0]
           | ((uint32_t)p[1] << 8)
           | ((uint32_t)p[2] << 16)
           | ((uint32_t)p[3] << 24);
}

static uint16_t pea_read_le16(const unsigned char *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

/* 只读取一颗豌豆图片；白色背景按透明处理。 */
static int load_pea_image(const char *path)
{
    FILE *fp = fopen(path, "rb");
    unsigned char file_header[14];
    unsigned char info_header[40];
    uint32_t data_offset;
    int32_t width;
    int32_t raw_height;
    uint16_t bpp;
    uint32_t compression;
    int height;
    int bytes_per_pixel;
    uint32_t row_stride;
    unsigned char *raw = NULL;
    uint32_t *pixels = NULL;
    int x;
    int y;

    free(pea_image.pixels);
    memset(&pea_image, 0, sizeof(pea_image));

    if(fp == NULL)
    {
        perror(path);
        return -1;
    }

    if(fread(file_header, 1, sizeof(file_header), fp) != sizeof(file_header) ||
       fread(info_header, 1, sizeof(info_header), fp) != sizeof(info_header) ||
       memcmp(file_header, "BM", 2) != 0)
    {
        fprintf(stderr, "不是有效的 BMP: %s\n", path);
        fclose(fp);
        return -1;
    }

    data_offset = pea_read_le32(file_header + 10);
    width = (int32_t)pea_read_le32(info_header + 4);
    raw_height = (int32_t)pea_read_le32(info_header + 8);
    bpp = pea_read_le16(info_header + 14);
    compression = pea_read_le32(info_header + 16);

    if(width <= 0 || width > 256 || raw_height == 0 ||
       raw_height > 256 || raw_height < -256 ||
       (bpp != 24 && bpp != 32) || compression != 0)
    {
        fprintf(stderr, "不支持的子弹 BMP: %s\n", path);
        fclose(fp);
        return -1;
    }

    height = raw_height < 0 ? -raw_height : raw_height;
    bytes_per_pixel = bpp / 8;
    row_stride = ((uint32_t)width * (uint32_t)bytes_per_pixel + 3u) & ~3u;

    raw = malloc((size_t)row_stride * (size_t)height);
    pixels = malloc((size_t)width * (size_t)height * sizeof(uint32_t));
    if(raw == NULL || pixels == NULL)
    {
        fprintf(stderr, "子弹图片内存不足\n");
        free(raw);
        free(pixels);
        fclose(fp);
        return -1;
    }

    if(fseek(fp, (long)data_offset, SEEK_SET) != 0 ||
       fread(raw, 1, (size_t)row_stride * (size_t)height, fp) !=
           (size_t)row_stride * (size_t)height)
    {
        fprintf(stderr, "读取子弹 BMP 失败: %s\n", path);
        free(raw);
        free(pixels);
        fclose(fp);
        return -1;
    }

    fclose(fp);

    for(y = 0; y < height; y++)
    {
        int source_y = raw_height > 0 ? height - 1 - y : y;
        const unsigned char *row = raw + (size_t)source_y * row_stride;

        for(x = 0; x < width; x++)
        {
            const unsigned char *p = row + (size_t)x * bytes_per_pixel;
            unsigned char b = p[0];
            unsigned char g = p[1];
            unsigned char r = p[2];

            if(r >= PEA_WHITE_KEY_MIN &&
               g >= PEA_WHITE_KEY_MIN &&
               b >= PEA_WHITE_KEY_MIN)
            {
                pixels[(size_t)y * (size_t)width + (size_t)x] = 0u;
            }
            else
            {
                pixels[(size_t)y * (size_t)width + (size_t)x] =
                    0xFF000000u | ((uint32_t)r << 16)
                    | ((uint32_t)g << 8) | (uint32_t)b;
            }
        }
    }

    free(raw);
    pea_image.width = width;
    pea_image.height = height;
    pea_image.pixels = pixels;
    return 0;
}

int pea_init(void)
{
    int i;
    uint64_t now;

    free(pea_image.pixels);
    memset(&pea_image, 0, sizeof(pea_image));
    memset(bullets, 0, sizeof(bullets));
    memset(plant_active, 0, sizeof(plant_active));
    pea_ready = 0;

    for(i = 0; i < PEA_MAX_PLANTS; i++)
        timer_stop(&shoot_timers[i]);

    if(load_pea_image(PEA_BULLET_IMAGE) != 0)
        return -1;

    pea_ready = 1;
    now = get_time_ms();
    timer_start(&move_timer, now, GAME_BULLET_MOVE_INTERVAL_MS);
    return 0;
}

static int spawn_bullet(int shooter_center_x, uint64_t now)
{
    int i;

    for(i = 0; i < PEA_MAX_BULLETS; i++)
    {
        if(bullets[i].active)
            continue;

        bullets[i].active = 1;
        bullets[i].start_x = shooter_center_x + PEA_BULLET_SPAWN_OFFSET_X;
        bullets[i].x = bullets[i].start_x;
        bullets[i].y = PEA_BULLET_Y;
        bullets[i].start_time = now;
        return 1;
    }
    return 0;
}

int pea_update(uint64_t now, const int *plant_hp, const int *cell_x,
               int cell_count, int plant_width)
{
    int changed = 0;
    int i;

    if(!pea_ready)
        return 0;

    /* 先移动已经在飞行的子弹；新生成的子弹从当前帧才开始飞。 */
    if(timer_repeat(&move_timer, now))
    {
        for(i = 0; i < PEA_MAX_BULLETS; i++)
        {
            PeaBullet *bullet = &bullets[i];
            uint64_t elapsed;
            int new_x;

            if(!bullet->active)
                continue;

            elapsed = now - bullet->start_time;
            new_x = bullet->start_x +
                    (int)(elapsed * GAME_BULLET_SPEED_PX_PER_SEC / 1000u);

            /*
             * 用旧位置到新位置再加图片宽度扫过的横向区间检测命中，
             * 这样即使某帧卡顿、子弹跨过僵尸，也不会漏掉碰撞。
             */
            if(zombie_hit_by_pea(bullet->x, new_x + pea_image.width,
                                 PEA_DAMAGE))
            {
                bullet->active = 0;
                changed = 1;
                continue;
            }

            if(new_x >= LCD_WIDTH)
            {
                bullet->active = 0;
                changed = 1;
                continue;
            }

            if(new_x != bullet->x)
            {
                bullet->x = new_x;
                changed = 1;
            }
        }
    }

    /* 每个植物格子独立计时：到点先看前方有没有僵尸，再决定是否发射。 */
    if(cell_count > PEA_MAX_PLANTS)
        cell_count = PEA_MAX_PLANTS;

    for(i = 0; i < cell_count; i++)
    {
        if(plant_hp[i] > 0)
        {
            int center;

            if(!plant_active[i])
            {
                plant_active[i] = 1;
                timer_start(&shoot_timers[i], now,
                            GAME_PEA_SHOOT_INTERVAL_MS);
            }

            if(!timer_repeat(&shoot_timers[i], now))
                continue;

            center = (cell_x[i] + cell_x[i + 1]) / 2;
            if(zombie_has_ahead(center) &&
               spawn_bullet(center, now))
            {
                changed = 1;
            }
        }
        else if(plant_active[i])
        {
            plant_active[i] = 0;
            timer_stop(&shoot_timers[i]);
        }
    }

    (void)plant_width;
    return changed;
}

void pea_draw(void)
{
    int i;

    if(!pea_ready || pea_image.pixels == NULL)
        return;

    for(i = 0; i < PEA_MAX_BULLETS; i++)
    {
        PeaBullet *bullet = &bullets[i];
        int row;
        int col;

        if(!bullet->active)
            continue;

        for(row = 0; row < pea_image.height; row++)
        {
            for(col = 0; col < pea_image.width; col++)
            {
                uint32_t color = pea_image.pixels[
                    (size_t)row * (size_t)pea_image.width + (size_t)col];

                if(color == 0u)
                    continue;

                display_point(bullet->x + col, bullet->y + row,
                              (int)color);
            }
        }
    }
}

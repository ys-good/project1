#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game_timer.h"
#include "game_config.h"
#include "zombie.h"

typedef struct
{
    int width;
    int height;
    uint32_t *pixels;       /* 0 表示透明，其余为 0xAARRGGBB */
} ZombieFrame;

typedef struct
{
    int x;
    int frame;
    int active;
} Zombie;

static ZombieFrame zombie_frames[ZOMBIE_FRAME_COUNT];
static int zombie_frame_count;

static Zombie zombies[GAME_ZOMBIE_TOTAL_COUNT];
static int zombie_spawned;
static int zombie_started;

static GameTimer zombie_spawn_timer;
static GameTimer zombie_move_timer;
static GameTimer zombie_anim_timer;

static uint32_t read_le32(const unsigned char *p)
{
    return (uint32_t)p[0]
           | ((uint32_t)p[1] << 8)
           | ((uint32_t)p[2] << 16)
           | ((uint32_t)p[3] << 24);
}

static uint16_t read_le16(const unsigned char *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

/* 读取 24/32 位无压缩 BMP；白色作为透明色，和现有显示函数保持一致。 */
static int load_zombie_frame(const char *path, ZombieFrame *frame)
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

    if (fp == NULL)
    {
        perror(path);
        return -1;
    }

    if (fread(file_header, 1, sizeof(file_header), fp) != sizeof(file_header) ||
        fread(info_header, 1, sizeof(info_header), fp) != sizeof(info_header) ||
        memcmp(file_header, "BM", 2) != 0)
    {
        fprintf(stderr, "不是有效的 BMP: %s\n", path);
        fclose(fp);
        return -1;
    }

    data_offset = read_le32(file_header + 10);
    width = (int32_t)read_le32(info_header + 4);
    raw_height = (int32_t)read_le32(info_header + 8);
    bpp = read_le16(info_header + 14);
    compression = read_le32(info_header + 16);

    if (width <= 0 || raw_height == 0 || width > 2048 ||
        raw_height > 2048 || raw_height < -2048 ||
        (bpp != 24 && bpp != 32) || compression != 0)
    {
        fprintf(stderr, "不支持的僵尸 BMP 格式: %s\n", path);
        fclose(fp);
        return -1;
    }

    height = raw_height < 0 ? -raw_height : raw_height;
    bytes_per_pixel = bpp / 8;
    row_stride = ((uint32_t)width * (uint32_t)bytes_per_pixel + 3u) & ~3u;

    raw = malloc((size_t)row_stride * (size_t)height);
    pixels = malloc((size_t)width * (size_t)height * sizeof(uint32_t));
    if (raw == NULL || pixels == NULL)
    {
        fprintf(stderr, "僵尸帧内存不足: %s\n", path);
        free(raw);
        free(pixels);
        fclose(fp);
        return -1;
    }

    if (fseek(fp, (long)data_offset, SEEK_SET) != 0 ||
        fread(raw, 1, (size_t)row_stride * (size_t)height, fp) !=
            (size_t)row_stride * (size_t)height)
    {
        fprintf(stderr, "读取僵尸 BMP 像素失败: %s\n", path);
        free(raw);
        free(pixels);
        fclose(fp);
        return -1;
    }

    fclose(fp);

    for (y = 0; y < height; y++)
    {
        int source_y = raw_height > 0 ? height - 1 - y : y;
        const unsigned char *row = raw + (size_t)source_y * row_stride;

        for (x = 0; x < width; x++)
        {
            const unsigned char *p = row + (size_t)x * bytes_per_pixel;
            unsigned char b = p[0];
            unsigned char g = p[1];
            unsigned char r = p[2];

            if (r == 255 && g == 255 && b == 255)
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
    frame->width = width;
    frame->height = height;
    frame->pixels = pixels;
    return 0;
}

int zombie_init(void)
{
    int loaded = 0;
    int i;

    for (i = 1; i <= ZOMBIE_FRAME_COUNT; i++)
    {
        char path[256];

        snprintf(path, sizeof(path), ZOMBIE_FRAME_PATH_FMT, i);
        if (load_zombie_frame(path, &zombie_frames[loaded]) == 0)
        {
            loaded++;
        }
    }

    zombie_frame_count = loaded;
    if (zombie_frame_count == 0)
    {
        fprintf(stderr, "没有加载到任何僵尸帧\n");
        return -1;
    }

    srand((unsigned int)get_time_ms());
    zombie_reset();
    return 0;
}

void zombie_reset(void)
{
    memset(zombies, 0, sizeof(zombies));
    zombie_spawned = 0;
    zombie_started = 0;
    timer_stop(&zombie_spawn_timer);
    timer_stop(&zombie_move_timer);
    timer_stop(&zombie_anim_timer);
}

void zombie_begin(uint64_t now)
{
    if (zombie_started)
    {
        return;
    }

    zombie_started = 1;
    timer_start(&zombie_spawn_timer, now, GAME_ZOMBIE_FIRST_SPAWN_DELAY_MS);
    timer_start(&zombie_move_timer, now, GAME_ZOMBIE_MOVE_INTERVAL_MS);
    timer_start(&zombie_anim_timer, now, GAME_ZOMBIE_ANIM_INTERVAL_MS);
}

static uint64_t next_spawn_interval(void)
{
    uint64_t jitter;

    jitter = (uint64_t)(rand() % (int)(GAME_ZOMBIE_SPAWN_JITTER_MS + 1u));
    return GAME_ZOMBIE_SPAWN_INTERVAL_MS + jitter;
}

static void spawn_zombie(uint64_t now)
{
    int index = zombie_spawned;
    int frame_width = zombie_frame_count > 0 ? zombie_frames[0].width : 0;

    if (index >= (int)GAME_ZOMBIE_TOTAL_COUNT)
    {
        timer_stop(&zombie_spawn_timer);
        return;
    }

    zombies[index].x = (int)GAME_SCREEN_WIDTH - frame_width;
    zombies[index].frame = 0;
    zombies[index].active = 1;
    zombie_spawned++;

    if (zombie_spawned < (int)GAME_ZOMBIE_TOTAL_COUNT)
    {
        timer_start(&zombie_spawn_timer, now, next_spawn_interval());
    }
    else
    {
        timer_stop(&zombie_spawn_timer);
    }
}

int zombie_update(uint64_t now)
{
    int dirty = 0;
    int i;

    if (!zombie_started)
    {
        return 0;
    }

    if (timer_repeat(&zombie_move_timer, now))
    {
        for (i = 0; i < (int)GAME_ZOMBIE_TOTAL_COUNT; i++)
        {
            if (zombies[i].active)
            {
                zombies[i].x -= (int)GAME_ZOMBIE_MOVE_STEP_PX;
                dirty = 1;
            }
        }
    }

    if (timer_repeat(&zombie_anim_timer, now) && zombie_frame_count > 0)
    {
        for (i = 0; i < (int)GAME_ZOMBIE_TOTAL_COUNT; i++)
        {
            if (zombies[i].active)
            {
                zombies[i].frame =
                    (zombies[i].frame + 1) % zombie_frame_count;
                dirty = 1;
            }
        }
    }

    if (timer_check(&zombie_spawn_timer, now))
    {
        spawn_zombie(now);
        dirty = 1;
    }

    return dirty;
}

void zombie_draw(int *canvas)
{
    int i;

    if (canvas == NULL || zombie_frame_count <= 0)
    {
        return;
    }

    for (i = 0; i < (int)GAME_ZOMBIE_TOTAL_COUNT; i++)
    {
        const ZombieFrame *frame;
        int frame_index;
        int y;
        int row;

        if (!zombies[i].active)
        {
            continue;
        }

        frame_index = zombies[i].frame % zombie_frame_count;
        frame = &zombie_frames[frame_index];
        if (frame->pixels == NULL)
        {
            continue;
        }

        y = (int)GAME_LAWN_BOTTOM_Y - frame->height;
        for (row = 0; row < frame->height; row++)
        {
            int dest_y = y + row;
            int col;

            if (dest_y < 0 || dest_y >= (int)GAME_SCREEN_HEIGHT)
            {
                continue;
            }

            for (col = 0; col < frame->width; col++)
            {
                int dest_x = zombies[i].x + col;
                uint32_t pixel = frame->pixels[
                    (size_t)row * (size_t)frame->width + (size_t)col];

                if (dest_x < 0 || dest_x >= (int)GAME_SCREEN_WIDTH || pixel == 0u)
                {
                    continue;
                }

                canvas[dest_y * (int)GAME_SCREEN_WIDTH + dest_x] = (int)pixel;
            }
        }
    }
}

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "game_config.h"
#include "game_strategy.h"
#include "game_timer.h"
#include "lcd.h"
#include "zombie.h"

typedef struct
{
    int width;
    int height;
    uint32_t *pixels;       /* 0 表示透明，其余为 0xAARRGGBB */
} ZombieFrame;

typedef enum
{
    ZOMBIE_STATE_WALK,
    ZOMBIE_STATE_EAT
} ZombieState;

typedef struct
{
    int active;
    int x;                  /* 僵尸右边界；绘制时按帧宽向左对齐 */
    int hp;
    ZombieState state;
    int frame;
    int target;             /* 正在啃食的植物格子，-1 表示没有 */
    GameTimer eat_timer;
} Zombie;

static ZombieFrame walk_frames[ZOMBIE_WALK_FRAME_COUNT];
static ZombieFrame eat_frames[ZOMBIE_EAT_FRAME_COUNT];
static Zombie zombies[GAME_ZOMBIE_TOTAL_COUNT];
static int zombie_spawn_count;
static int zombie_ready;
static GameTimer spawn_timer;
static GameTimer move_timer;
static GameTimer anim_timer;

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

/* 读取 24/32 位无压缩 BMP，接近白色的背景一律做透明色处理。 */
static int load_frame(const char *path, ZombieFrame *frame)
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

    memset(frame, 0, sizeof(*frame));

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

    data_offset = read_le32(file_header + 10);
    width = (int32_t)read_le32(info_header + 4);
    raw_height = (int32_t)read_le32(info_header + 8);
    bpp = read_le16(info_header + 14);
    compression = read_le32(info_header + 16);

    if(width <= 0 || width > 1024 || raw_height == 0 ||
       raw_height > 1024 || raw_height < -1024 ||
       (bpp != 24 && bpp != 32) || compression != 0)
    {
        fprintf(stderr, "不支持的僵尸帧 BMP: %s\n", path);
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
        fprintf(stderr, "僵尸帧内存不足: %s\n", path);
        free(raw);
        free(pixels);
        fclose(fp);
        return -1;
    }

    if(fseek(fp, (long)data_offset, SEEK_SET) != 0 ||
       fread(raw, 1, (size_t)row_stride * (size_t)height, fp) !=
           (size_t)row_stride * (size_t)height)
    {
        fprintf(stderr, "读取僵尸帧失败: %s\n", path);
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

            /* 行走帧是纯白底，啃咬帧是略偏灰的白底，统一按亮白背景剔除。 */
            if(r >= ZOMBIE_WHITE_KEY_MIN &&
               g >= ZOMBIE_WHITE_KEY_MIN &&
               b >= ZOMBIE_WHITE_KEY_MIN)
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

static void free_frames(void)
{
    int i;

    for(i = 0; i < ZOMBIE_WALK_FRAME_COUNT; i++)
    {
        free(walk_frames[i].pixels);
        memset(&walk_frames[i], 0, sizeof(walk_frames[i]));
    }
    for(i = 0; i < ZOMBIE_EAT_FRAME_COUNT; i++)
    {
        free(eat_frames[i].pixels);
        memset(&eat_frames[i], 0, sizeof(eat_frames[i]));
    }
}

int zombie_init(void)
{
    int i;
    char path[256];
    uint64_t now;

    free_frames();
    zombie_ready = 0;
    zombie_spawn_count = 0;
    memset(zombies, 0, sizeof(zombies));

    for(i = 1; i <= ZOMBIE_WALK_FRAME_COUNT; i++)
    {
        snprintf(path, sizeof(path), ZOMBIE_WALK_FRAME_FMT, i);
        if(load_frame(path, &walk_frames[i - 1]) != 0)
        {
            free_frames();
            return -1;
        }
    }

    for(i = 1; i <= ZOMBIE_EAT_FRAME_COUNT; i++)
    {
        snprintf(path, sizeof(path), ZOMBIE_EAT_FRAME_FMT, i);
        if(load_frame(path, &eat_frames[i - 1]) != 0)
        {
            free_frames();
            return -1;
        }
    }

    zombie_ready = 1;
    now = get_time_ms();
    timer_start(&spawn_timer, now, GAME_ZOMBIE_FIRST_SPAWN_DELAY_MS);
    timer_start(&move_timer, now, GAME_ZOMBIE_MOVE_INTERVAL_MS);
    timer_start(&anim_timer, now, GAME_ZOMBIE_ANIM_INTERVAL_MS);
    return 0;
}

/* 在当前格子配置中查找僵尸接触范围内的最右侧植物。 */
static int find_plant_for_x(int zombie_x, int zombie_width,
                            const int *plant_hp, const int *cell_x,
                            int cell_count, int plant_width,
                            int *target, int *contact_x)
{
    int i;
    int best = -1;
    int best_right = 0;

    for(i = 0; i < cell_count; i++)
    {
        int center;
        int left;
        int right;

        if(plant_hp[i] <= 0)
            continue;

        center = (cell_x[i] + cell_x[i + 1]) / 2;
        left = center - plant_width / 2;
        right = left + plant_width;

        /* 僵尸范围 [zombie_x - width, zombie_x] 与植物范围有接触或重叠。 */
        if(zombie_x - zombie_width <= right && zombie_x > left &&
           (best < 0 || right > best_right))
        {
            best = i;
            best_right = right;
        }
    }

    if(best < 0)
        return 0;

    *target = best;
    *contact_x = best_right + zombie_width;
    return 1;
}

static void start_eating(Zombie *zombie, int target, uint64_t now)
{
    zombie->state = ZOMBIE_STATE_EAT;
    zombie->target = target;
    zombie->frame = 0;
    timer_start(&zombie->eat_timer, now, GAME_ZOMBIE_EAT_INTERVAL_MS);
}

static void stop_eating(Zombie *zombie)
{
    zombie->state = ZOMBIE_STATE_WALK;
    zombie->target = -1;
    zombie->frame = 0;
    timer_stop(&zombie->eat_timer);
}

int zombie_update(uint64_t now, int *plant_hp, const int *cell_x,
                  int cell_count, int plant_width)
{
    int changed = 0;
    int walk_width;
    int step;
    int i;

    if(!zombie_ready)
        return 0;

    walk_width = walk_frames[0].width;
    step = (int)GAME_ZOMBIE_MOVE_STEP_PX;

    /* 1. 四帧行走/啃咬动画。两个动作都按相同的四帧速度循环。 */
    if(timer_repeat(&anim_timer, now))
    {
        for(i = 0; i < (int)GAME_ZOMBIE_TOTAL_COUNT; i++)
        {
            if(!zombies[i].active)
                continue;

            if(zombies[i].state == ZOMBIE_STATE_WALK)
                zombies[i].frame = (zombies[i].frame + 1) % ZOMBIE_WALK_FRAME_COUNT;
            else
                zombies[i].frame = (zombies[i].frame + 1) % ZOMBIE_EAT_FRAME_COUNT;
            changed = 1;
        }
    }

    /*
     * 2. 啃食结算：eat_timer 从啃咬动作开始时启动，满 1 秒才扣一次血，
     *    不做逐帧的线性扣血。被啃植物耐久归零后僵尸恢复行走。
     */
    for(i = 0; i < (int)GAME_ZOMBIE_TOTAL_COUNT; i++)
    {
        Zombie *zombie = &zombies[i];

        if(!zombie->active || zombie->state != ZOMBIE_STATE_EAT)
            continue;

        if(zombie->target < 0 || zombie->target >= cell_count ||
           plant_hp[zombie->target] <= 0)
        {
            stop_eating(zombie);
            changed = 1;
            continue;
        }

        if(timer_repeat(&zombie->eat_timer, now))
        {
            plant_hp[zombie->target] -= ZOMBIE_EAT_DPS;
            if(plant_hp[zombie->target] <= 0)
            {
                plant_hp[zombie->target] = 0;
                stop_eating(zombie);
            }
            changed = 1;
        }
    }

    /* 3. 行走和接触植物：每一格移动计时器到点后只走一步。 */
    if(timer_repeat(&move_timer, now))
    {
        for(i = 0; i < (int)GAME_ZOMBIE_TOTAL_COUNT; i++)
        {
            Zombie *zombie = &zombies[i];
            int target;
            int contact_x;
            int next_x;

            if(!zombie->active || zombie->state != ZOMBIE_STATE_WALK)
                continue;

            /* 植物可能刚好种在僵尸身上，先处理已经接触的情况。 */
            if(find_plant_for_x(zombie->x, walk_width, plant_hp,
                                cell_x, cell_count, plant_width,
                                &target, &contact_x))
            {
                start_eating(zombie, target, now);
                changed = 1;
                continue;
            }

            next_x = zombie->x - step;
            if(find_plant_for_x(next_x, walk_width, plant_hp,
                                cell_x, cell_count, plant_width,
                                &target, &contact_x))
            {
                /* 停在植物右侧，不穿进植物图片。 */
                zombie->x = contact_x;
                start_eating(zombie, target, now);
            }
            else
            {
                zombie->x = next_x;
            }
            changed = 1;
        }
    }

    /* 4. 按项目宏定义的准备时间和间隔依次生成，共 5 只。 */
    if(timer_check(&spawn_timer, now))
    {
        if(zombie_spawn_count < (int)GAME_ZOMBIE_TOTAL_COUNT)
        {
            Zombie *zombie = &zombies[zombie_spawn_count];

            zombie->active = 1;
            zombie->x = LCD_WIDTH;      /* 右边缘生成，整体在屏幕上 */
            zombie->hp = ZOMBIE_HP;
            zombie->state = ZOMBIE_STATE_WALK;
            zombie->frame = 0;
            zombie->target = -1;
            timer_stop(&zombie->eat_timer);

            zombie_spawn_count++;
            if(zombie_spawn_count < (int)GAME_ZOMBIE_TOTAL_COUNT)
                timer_start(&spawn_timer, now, GAME_ZOMBIE_SPAWN_INTERVAL_MS);
            changed = 1;
        }
    }

    return changed;
}

int zombie_has_ahead(int x)
{
    int i;

    if(!zombie_ready)
        return 0;

    for(i = 0; i < (int)GAME_ZOMBIE_TOTAL_COUNT; i++)
    {
        if(zombies[i].active && zombies[i].x > x)
            return 1;
    }
    return 0;
}

int zombie_hit_by_pea(int left, int right, int damage)
{
    int i;
    int best = -1;
    int best_x = 0;
    int walk_width;
    Zombie *zombie;

    if(!zombie_ready)
        return 0;

    walk_width = walk_frames[0].width;

    /* 豌豆从左向右飞，命中范围内最靠左的僵尸最先被撞到。 */
    for(i = 0; i < (int)GAME_ZOMBIE_TOTAL_COUNT; i++)
    {
        int body_left;
        int body_right;

        if(!zombies[i].active)
            continue;

        body_left = zombies[i].x - walk_width;
        body_right = zombies[i].x;
        if(body_right > left && body_left < right &&
           (best < 0 || zombies[i].x < best_x))
        {
            best = i;
            best_x = zombies[i].x;
        }
    }

    if(best < 0)
        return 0;

    zombie = &zombies[best];
    zombie->hp -= damage;
    if(zombie->hp <= 0)
    {
        zombie->hp = 0;
        zombie->active = 0;
        stop_eating(zombie);
    }
    return 1;
}

int zombie_any_passed(int left_x)
{
    int i;
    int walk_width;

    if(!zombie_ready)
        return 0;

    walk_width = walk_frames[0].width;
    for(i = 0; i < (int)GAME_ZOMBIE_TOTAL_COUNT; i++)
    {
        if(zombies[i].active &&
           zombies[i].x - walk_width < left_x)
            return 1;
    }
    return 0;
}

int zombie_all_dead(void)
{
    int i;

    if(!zombie_ready ||
       zombie_spawn_count < (int)GAME_ZOMBIE_TOTAL_COUNT)
        return 0;

    for(i = 0; i < (int)GAME_ZOMBIE_TOTAL_COUNT; i++)
    {
        if(zombies[i].active)
            return 0;
    }
    return 1;
}

void zombie_draw(void)
{
    int i;

    if(!zombie_ready)
        return;

    for(i = 0; i < (int)GAME_ZOMBIE_TOTAL_COUNT; i++)
    {
        Zombie *zombie = &zombies[i];
        ZombieFrame *frame;
        const uint32_t *pixels;
        int x;
        int y;
        int row;
        int col;

        if(!zombie->active)
            continue;

        /*
         * 行走帧宽 80，啃咬帧宽 90；两者右边距相同，所以统一以右边界
         * zombie->x 对齐，切换动作时身体不会左右跳。
         */
        if(zombie->state == ZOMBIE_STATE_WALK)
            frame = &walk_frames[zombie->frame % ZOMBIE_WALK_FRAME_COUNT];
        else
            frame = &eat_frames[zombie->frame % ZOMBIE_EAT_FRAME_COUNT];

        if(frame->pixels == NULL)
            continue;

        pixels = frame->pixels;
        x = zombie->x - frame->width;
        y = ZOMBIE_GROUND_Y - frame->height;

        for(row = 0; row < frame->height; row++)
        {
            int dest_y = y + row;

            for(col = 0; col < frame->width; col++)
            {
                uint32_t color =
                    pixels[(size_t)row * (size_t)frame->width + (size_t)col];

                if(color == 0u)
                    continue;

                display_point(x + col, dest_y, (int)color);
            }
        }
    }
}

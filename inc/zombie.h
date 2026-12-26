#ifndef ZOMBIE_H
#define ZOMBIE_H

#include <stdint.h>

/* 行走和啃咬各四帧。图片文件和 background1.bmp 放在同一个运行目录。 */
#define ZOMBIE_WALK_FRAME_COUNT 4
#define ZOMBIE_EAT_FRAME_COUNT 4
#define ZOMBIE_WALK_FRAME_FMT "jiangshi%d.bmp"
#define ZOMBIE_EAT_FRAME_FMT "kenyao%d.bmp"

/* 素材背景是白色或略偏灰的白，达到这个亮度的像素按透明处理。 */
#define ZOMBIE_WHITE_KEY_MIN 240

/* 僵尸脚底对齐的草坪下边界。 */
#define ZOMBIE_GROUND_Y 298

/*
 * 加载行走/啃咬各四帧，清空上一局僵尸并启动生成、移动、动画计时器。
 * 任意一帧加载失败返回 -1。
 */
int zombie_init(void);

/*
 * 推进僵尸状态，必须由显示线程调用，并与 plant_hp 的读写共用同一把锁。
 * @plant_hp:   9 个格子的植物当前耐久，0 表示空地；僵尸啃食会直接扣减
 * @cell_x:     10 个格子边界坐标，格子 i 的范围是 cell_x[i] ~ cell_x[i+1]
 * @cell_count: 格子数量
 * @plant_width:植物图片宽度，用于判断僵尸的接触位置
 * 返回 1 表示发生了生成、移动、换帧或扣血，显示线程需要重绘。
 */
int zombie_update(uint64_t now, int *plant_hp, const int *cell_x,
                  int cell_count, int plant_width);

/* 把当前所有僵尸画到当前绘制目标（显示线程的后台画布）上。 */
void zombie_draw(void);

#endif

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

/* 判断 x 右侧是否还有活僵尸，供豌豆射手决定是否开枪。 */
int zombie_has_ahead(int x);

/*
 * 判断豌豆的横向区间 [left, right) 是否命中僵尸并扣 damage 点血。
 * 同一行只取最靠左（离射手最近）的僵尸；命中返回 1，未命中返回 0。
 * 僵尸血量归零后立即失活，不再生成、移动或啃食。
 */
int zombie_hit_by_pea(int left, int right, int damage);

/* 判断是否有活僵尸的前缘越过左边界 left_x，用于判定失败。 */
int zombie_any_passed(int left_x);

/* 5 只僵尸是否已经全部生成并且全部死亡，用于判定过关。 */
int zombie_all_dead(void);

/* 把当前所有僵尸画到当前绘制目标（显示线程的后台画布）上。 */
void zombie_draw(void);

#endif

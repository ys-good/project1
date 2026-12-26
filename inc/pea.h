#ifndef PEA_H
#define PEA_H

#include <stdint.h>

#define PEA_MAX_PLANTS       9
#define PEA_MAX_BULLETS      24
#define PEA_BULLET_IMAGE     "zidan.bmp"
#define PEA_WHITE_KEY_MIN    240
#define PEA_BULLET_Y         225    /* 子弹图片左上角纵坐标 */
#define PEA_BULLET_SPAWN_OFFSET_X 20 /* 从植物中心向右偏移出膛 */

/*
 * 加载子弹图片，并清空所有植物射手计时器和飞行中的子弹。
 * 子弹图片加载失败返回 -1。
 */
int pea_init(void);

/*
 * 更新豌豆射手和子弹，显示线程调用，并和植物耐久数组共用同一把锁。
 * @plant_hp:   9 个格子的植物当前耐久，0 表示空地
 * @cell_x:     10 个格子边界坐标
 * @cell_count: 格子数量
 * @plant_width:植物图片宽度
 * 返回 1 表示有子弹生成、移动、命中或消失，需要重绘。
 */
int pea_update(uint64_t now, const int *plant_hp, const int *cell_x,
               int cell_count, int plant_width);

/* 把当前所有飞行中的子弹画到显示线程的后台画布上。 */
void pea_draw(void);

#endif

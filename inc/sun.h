#ifndef SUN_H
#define SUN_H

#include <stdint.h>

typedef enum
{
    SUN_NONE,       // 不显示
    SUN_FALLING,    // 下落中
    SUN_STAY        // 停留
} SunState;

typedef struct
{
    int x, y;           // 图片左上角的屏幕坐标
    int target_y;       // 下落终点
    SunState state;
    uint64_t born_time; // 生成时刻，单位为毫秒
} Sun;

// 由显示线程初始化并绘制场景中的阳光，不改变阳光余额。
void sun_init(void);
// 生成、移动或消失时返回 1，通知显示线程重绘；等待或停留时返回 0。
int sun_update(uint64_t now);
// 按上次绘制的位置判断点击，命中则移除阳光并返回奖励，否则返回 0。
int sun_collect(int x, int y, uint64_t now);
void sun_draw(void);

#endif

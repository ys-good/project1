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
void sun_draw(void);

#endif

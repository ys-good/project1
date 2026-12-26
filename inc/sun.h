#ifndef SUN_H
#define SUN_H

#include <stdint.h>

typedef enum
{
    SUN_NONE,       // 不显示
    SUN_FALLING,    // 下落中
    SUN_STAY,       // 停留
    SUN_COLLECTING  // 飞向左上角
} SunState;

typedef enum
{
    SUN_UNCHANGED,  // 画面不变
    SUN_CHANGED,    // 需要重绘
    SUN_COLLECTED   // 飞行结束，需要重绘并结算一次奖励
} SunUpdateResult;

typedef struct
{
    int x, y;           // 图片左上角的屏幕坐标
    int target_y;       // 下落终点
    SunState state;
    uint64_t born_time; // 生成时刻，单位为毫秒
    int start_x, start_y;  // 点击时的图片位置
    uint64_t collect_time; // 收集动画开始时刻，单位为毫秒
} Sun;

// 由显示线程初始化并绘制场景中的阳光，不改变阳光余额。
void sun_init(void);
// 更新位置和状态，仅在到达计数器时返回一次 SUN_COLLECTED。
SunUpdateResult sun_update(uint64_t now);
// 按上次绘制的位置判断点击，命中则开始飞行。
void sun_collect(int x, int y, uint64_t now);
void sun_draw(void);

#endif

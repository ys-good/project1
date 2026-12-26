#include "touch_convert.h"

struct event touch_convert(struct event p)
{
    // 保留 get_touch() 读取失败时的 -1，避免无效坐标被映射到屏幕上。
    if(p.x < 0 || p.x >= 1024 || p.y < 0 || p.y >= 600)
    {
        return p;
    }

    // 整数运算先乘后除，映射到 x = 0~799、y = 0~479。
    p.x = p.x * 800 / 1024;
    p.y = p.y * 480 / 600;
    return p;
}

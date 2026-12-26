#ifndef TOUCH_CONVERT_H
#define TOUCH_CONVERT_H

#include "event.h"

/*
    touch_convert: 将 1024×600 触摸坐标转换为 800×480 显示坐标。
    @p: 原始触摸事件，按值传入。
    返回转换后的事件，保留 way。坐标越界时原样返回。
*/
struct event touch_convert(struct event p);

#endif

#include "sun.h"
#include "lcd.h"

static Sun sun;

void sun_init(void)
{
    // 先固定位置，便于检查图片尺寸和透明效果。
    sun.x = 400;
    sun.y = 100;
    sun.target_y = sun.y;
    sun.state = SUN_STAY;
    sun.born_time = 0;
}

void sun_draw(void)
{
    if(sun.state != SUN_NONE)
        display_bmp_white(sun.x, sun.y, "yangguang.bmp");
}

#include <stddef.h>

#include "start_menu.h"
#include "lcd.h"
#include "event.h"
#include "touch_convert.h"

typedef enum
{
    MENU_ACTION_NONE = 0,       /* 点击空白处，不处理 */
    MENU_ACTION_START,          /* 点击红圈，开始关卡 */
    MENU_ACTION_GUIDE,          /* 点击黄圈，显示 guiding.bmp */
    MENU_ACTION_JIANGZHUANG     /* 点击左下向日葵区域，显示 jiangzhuang.bmp */
} MenuAction;

/* 矩形使用 800×480 显示坐标，右下边界为开区间。 */
typedef struct
{
    int x0;
    int y0;
    int x1;
    int y1;
} MenuRect;

/* 红圈：墓碑上的“开始 / 冒险模式”按钮。 */
static const MenuRect start_button = {410, 60, 720, 174};

/* 左下向日葵 / 阳光存钱罐：单独显示 jiangzhuang.bmp。 */
static const MenuRect jiangzhuang_region = {15, 220, 170, 440};

/*
 * 其余黄圈区域进入引导页。
 * 每个矩形都按截图里的图标/按钮位置单独列出，避免点击空白石头也误触。
 */
static const MenuRect guide_regions[] = {
    {20, 15, 310, 170},    /* 左上玩家木牌 */
    {415, 175, 700, 240},  /* 迷你游戏 */
    {415, 240, 705, 325},  /* 益智游戏 */
    {305, 310, 465, 455},  /* 图鉴 */
    {555, 330, 690, 455},  /* 选项 */
    {640, 335, 755, 460},  /* 帮助 */
    {705, 335, 800, 465}   /* 退出 */
};

/* 判断点是否落在矩形内；左/上边界包含，右/下边界不包含。 */
static int point_in_rect(const MenuRect *rect, int x, int y)
{
    return x >= rect->x0 && x < rect->x1 &&
           y >= rect->y0 && y < rect->y1;
}

/* 将一次点击分类：先判断红圈，再判断左下区域，最后逐个判断黄圈。 */
static MenuAction menu_classify_point(int x, int y)
{
    size_t i;

    if(point_in_rect(&start_button, x, y))
        return MENU_ACTION_START;

    if(point_in_rect(&jiangzhuang_region, x, y))
        return MENU_ACTION_JIANGZHUANG;

    for(i = 0; i < sizeof(guide_regions) / sizeof(guide_regions[0]); i++)
    {
        if(point_in_rect(&guide_regions[i], x, y))
            return MENU_ACTION_GUIDE;
    }

    return MENU_ACTION_NONE;
}

/*
 * 等待一次完整的触摸并返回显示坐标。
 * 菜单只需判断“抬起”位置，因此使用 p2；触摸失败返回 -1。
 */
static int read_menu_click(int *x, int *y)
{
    struct event p1, p2;

    get_touch(&p1, &p2);
    if(p1.x == -1 && p1.y == -1 && p2.x == -1 && p2.y == -1)
        return -1;

    p2 = touch_convert(p2);
    *x = p2.x;
    *y = p2.y;
    return 0;
}

/* 显示一张全屏说明图，任意一次点击后回到开始界面。 */
static int show_info_page(const char *path)
{
    int x, y;

    display_bmp(0, 0, (char *)path);

    if(read_menu_click(&x, &y) != 0)
        return -1;

    display_bmp(0, 0, START_MENU_IMAGE);
    return 0;
}

int start_menu_run(void)
{
    /* 程序启动后先显示开始界面。 */
    display_bmp(0, 0, START_MENU_IMAGE);

    while(1)
    {
        int x, y;
        MenuAction action;

        if(read_menu_click(&x, &y) != 0)
            return -1;

        action = menu_classify_point(x, y);
        if(action == MENU_ACTION_START)
            return 0;       /* 交给 main 创建游戏显示线程 */

        if(action == MENU_ACTION_GUIDE)
        {
            if(show_info_page(GUIDE_MENU_IMAGE) != 0)
                return -1;
        }
        else if(action == MENU_ACTION_JIANGZHUANG)
        {
            if(show_info_page(JIANGZHUANG_IMAGE) != 0)
                return -1;
        }

        /* MENU_ACTION_NONE：不重绘，保持当前画面不变。 */
    }
}

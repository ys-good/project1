#ifndef START_MENU_H
#define START_MENU_H

/*
 * 开始界面和操作引导使用的图片。
 * 当前和 background1.bmp 等素材一样使用相对文件名；
 * 如果以后统一放到 /IOT/dy，只需要在这里给两个文件名加前缀。
 */
#define START_MENU_IMAGE "start.bmp"
#define GUIDE_MENU_IMAGE "guiding.bmp"
#define JIANGZHUANG_IMAGE "jiangzhuang.bmp"

/*
 * 显示开始界面，并等待玩家点击“开始冒险模式”（红圈区域）。
 * 点击左下向日葵/阳光存钱罐区域显示 jiangzhuang.bmp，
 * 点击其他黄圈区域显示 guiding.bmp，
 * 两者都是再点击屏幕任意位置回到 start.bmp。
 * 点击其他区域保持开始界面不变。
 *
 * 返回值：
 *   0  玩家已选择开始，调用方可以创建游戏显示线程并进入关卡；
 *  -1  触摸读取失败。
 */
int start_menu_run(void);

#endif

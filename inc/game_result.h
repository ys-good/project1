#ifndef GAME_RESULT_H
#define GAME_RESULT_H

typedef enum
{
    GAME_RESULT_RUNNING = 0,    /* 对局进行中 */
    GAME_RESULT_WIN,            /* 僵尸全部死亡 */
    GAME_RESULT_LOSE            /* 有僵尸越过草坪 */
} GameResult;

#define VICTORY_IMAGE "victory.bmp"
#define FAILED_IMAGE  "failed.bmp"

/*
 * 结算图背景是白色。与图像边缘连通的白色/近白色背景按透明处理，
 * 图案内部的白色文字和亮部保留；阈值与僵尸帧的白色背景处理一致。
 */
#define RESULT_WHITE_KEY_MIN 240

/*
 * 根据僵尸状态判断当前对局结果。
 * 失败优先：只要有一只僵尸的前缘越过 left_boundary_x 就返回失败；
 * 否则全部 5 只僵尸都已出生且死亡时返回成功；其余返回进行中。
 */
GameResult game_result_check(int left_boundary_x);

/*
 * 去掉结果图与边缘连通的白底，把图案直接叠加到当前画面上，再播放提示音。
 * 成功后显示 victory.bmp 并响两下（di-di---）；
 * 失败后显示 failed.bmp 并响三下（di--di--di-）。
 */
void game_result_show(GameResult result);

#endif

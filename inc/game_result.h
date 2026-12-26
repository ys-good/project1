#ifndef GAME_RESULT_H
#define GAME_RESULT_H

#include <stdint.h>

typedef enum
{
    GAME_RESULT_RUNNING = 0,    /* 对局进行中 */
    GAME_RESULT_WIN,            /* 僵尸全部死亡 */
    GAME_RESULT_LOSE            /* 有僵尸越过草坪 */
} GameResult;

#define VICTORY_IMAGE "victory.bmp"
#define FAILED_IMAGE  "failed.bmp"

/* 每局显示线程开始时调用，清掉上一局还没结算的胜负事件。 */
void game_result_reset(void);

/*
 * 根据僵尸状态判断当前对局结果。
 * 失败优先：只要有一只僵尸的前缘越过 left_boundary_x 就返回失败；
 * 否则全部 5 只僵尸都已出生且死亡时返回成功；其余返回进行中。
 * 第一次检测到胜负事件时记下时刻，0.5 秒后才把结果返回给主流程。
 */
GameResult game_result_check(int left_boundary_x, uint64_t now);

/*
 * 显示结算图并播放提示音。
 * 直接调用 lcd.c 的 display_bmp_white，纯白像素不绘制，图案叠在当前画面上。
 * 成功后显示 victory.bmp 并响两下（di-di---）；
 * 失败后显示 failed.bmp 并响三下（di--di--di-）。
 */
void game_result_show(GameResult result);

#endif

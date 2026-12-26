#include <stdint.h>
#include <stdio.h>
#include <unistd.h>

#include "game_result.h"
#include "game_config.h"
#include "lcd.h"
#include "pwm.h"
#include "zombie.h"

static GameResult pending_result = GAME_RESULT_RUNNING;
static uint64_t pending_result_time;

/* 响 on_ms 毫秒，再静默 gap_ms 毫秒。 */
static void result_beep(unsigned int on_ms, unsigned int gap_ms)
{
    pwm_ctrl(1);
    usleep(on_ms * 1000u);
    pwm_ctrl(0);
    usleep(gap_ms * 1000u);
}

void game_result_reset(void)
{
    pending_result = GAME_RESULT_RUNNING;
    pending_result_time = 0;
}

GameResult game_result_check(int left_boundary_x, uint64_t now)
{
    if(pending_result == GAME_RESULT_RUNNING)
    {
        if(zombie_any_passed(left_boundary_x))
            pending_result = GAME_RESULT_LOSE;
        else if(zombie_all_dead())
            pending_result = GAME_RESULT_WIN;
        else
            return GAME_RESULT_RUNNING;

        pending_result_time = now;
    }

    if(now - pending_result_time < GAME_RESULT_SETTLE_DELAY_MS)
        return GAME_RESULT_RUNNING;

    return pending_result;
}

void game_result_show(GameResult result)
{
    char *path;

    if(result != GAME_RESULT_WIN && result != GAME_RESULT_LOSE)
        return;

    path = (result == GAME_RESULT_WIN) ? (char *)VICTORY_IMAGE
                                       : (char *)FAILED_IMAGE;

    /*
     * 结算图直接叠在当前画面上：先关掉后台画布，让 display_point 写真实屏幕，
     * 再交给 lcd.c 的 display_bmp_white 解码并跳过纯白像素。
     * 图片的宽、高、色深、行填充都由 display_bmp_white 从文件头读取，
     * 不再假设固定 800×480 / 54 字节偏移。
     */
    buffer_disable();
    // 500×300 的结算图在 800×480 屏幕上居中。
    display_bmp_white(150, 90, path);

    if(result == GAME_RESULT_WIN)
    {
        /* di-di--- */
        result_beep(GAME_RESULT_BEEP_MS, GAME_RESULT_WIN_GAP_MS);
        result_beep(GAME_RESULT_BEEP_MS, GAME_RESULT_WIN_TAIL_MS);
    }
    else
    {
        /* di--di--di- */
        result_beep(GAME_RESULT_BEEP_MS, GAME_RESULT_LOSE_GAP_MS);
        result_beep(GAME_RESULT_BEEP_MS, GAME_RESULT_LOSE_GAP_MS);
        result_beep(GAME_RESULT_BEEP_MS, GAME_RESULT_LOSE_TAIL_MS);
    }
}

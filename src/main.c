#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "game_config.h"
#include "game_strategy.h"
#include "game_timer.h"
#include "lcd.h"
#include "event.h"
#include "sun.h"
#include "zombie.h"
#include "pea.h"
#include "game_result.h"
#include "touch_convert.h"
#include "start_menu.h"
#include "pwm.h"
#include "music.h"

#define PLANT_W 80
#define PLANT_H 80
#define PEA_CARD_IMAGE "kapian_wandou.bmp"
#define PEA_CARD_DISABLED_IMAGE "kapian_wandou2.bmp"
#define MUSIC_X (LCD_WIDTH - 30)
#define MUSIC_Y 30
#define MUSIC_RADIUS 29
#define TAP_TOLERANCE 15  // 允许手指轻点时有少量偏移，单位为屏幕像素

// 草坪九个格子的左右边界，使用 800×480 显示屏坐标
const int grass_x[10] = {32, 120, 190, 280, 360, 435, 524, 594, 680, 780};
int grass[9] = {0};    // 0 空地，正数为植物当前耐久
int sun_num = GAME_START_SUN;     // 当前阳光数量
int music_playing = 1; // 进入关卡时自动播放，0 表示暂停
GameTimer pea_cd = {0};           // 豌豆射手卡片冷却，开局可直接种植
struct event sun_tap = {OTH, -1, -1};  // 主线程提交轻点，显示线程处理一次
int func_flag = 1;     // 1 运行，0 退出
GameResult game_state = GAME_RESULT_RUNNING;  // 当前对局状态，结束时由显示线程写入
pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

// 显示和种植共用同一判断，调用时必须已经持有 lock。
int pea_card_ready(uint64_t now)
{
    return sun_num >= PEA_SHOOTER_SUNCOST &&
           timer_remaining(&pea_cd, now) == 0;
}

// 显示线程独占画布和 LCD，主线程只更新共享数据。
void *display_task(void *arg)
{
    (void)arg;
    int drawn[9] = {0};
    int last_sun = -1;
    int last_card_ready = -1;
    int last_playing = -1;

    buffer_enable();
    if(zombie_init() != 0)
        fprintf(stderr, "僵尸素材加载失败，本局不生成僵尸\n");
    if(pea_init() != 0)
        fprintf(stderr, "子弹素材加载失败，本局无法发射\n");
    sun_init();
    game_result_reset();

    while(1)
    {
        int state[9];
        GameResult outcome = GAME_RESULT_RUNNING;
        int zombie_changed = 0;
        int pea_changed = 0;
        int card_ready = 0;
        SunUpdateResult sun_result;
        int running;

        pthread_mutex_lock(&lock);
        running = func_flag;
        uint64_t now = get_time_ms();

        // 先按当前画面判断阳光是否被点中，再更新阳光位置。
        if(sun_tap.x >= 0)
        {
            sun_collect(sun_tap.x, sun_tap.y, now);
            sun_tap.x = -1;
        }
        sun_result = sun_update(now);
        if(sun_result == SUN_COLLECTED)
            sun_num += GAME_SUN_VALUE;

        // 僵尸和植物的耐久共用一把锁，主线程种植时会等待这一帧结束。
        zombie_changed = zombie_update(now, grass, grass_x, 9, PLANT_W);

        // 探测失败/胜利事件；首次触发后由 game_result_check 延迟 0.5 秒结算。
        outcome = game_result_check(grass_x[0], now);
        if(outcome == GAME_RESULT_RUNNING)
        {
            pea_changed = pea_update(now, grass, grass_x, 9, PLANT_W);
            // 最后一只僵尸被豌豆打死时，这里记录成功事件。
            outcome = game_result_check(grass_x[0], now);
        }

        if(outcome != GAME_RESULT_RUNNING)
            game_state = outcome;

        int sun = sun_num;
        int playing = music_playing;
        card_ready = pea_card_ready(now);
        for(int i = 0; i < 9; i++)
            state[i] = grass[i] > 0;
        pthread_mutex_unlock(&lock);

        if(outcome != GAME_RESULT_RUNNING)
        {
            // 结果图由显示线程绘制，蜂鸣器也由这里按成功/失败节奏播放。
            game_result_show(outcome);

            // 等待主线程收到“点击任意位置”，然后结束本局显示线程。
            while(1)
            {
                int result_running;
                pthread_mutex_lock(&lock);
                result_running = func_flag;
                pthread_mutex_unlock(&lock);
                if(!result_running)
                    break;
                usleep(GAME_LOOP_SLEEP_US);
            }
            break;
        }

        if(sun < 0) sun = 0;
        if(sun > 999) sun = 999;

        // 首帧、阳光变化、卡片状态、植物增减都需要更新静态底图。
        int rebuild = (card_ready != last_card_ready) || (last_sun < 0);
        int base_changed = rebuild || sun != last_sun || playing != last_playing;
        for(int i = 0; i < 9; i++)
        {
            if(state[i] != drawn[i])
                base_changed = 1;
            if(drawn[i] && !state[i])
                rebuild = 1;  // 旧植物已消失，底图里还留着它，必须重建
        }

        if(base_changed || zombie_changed || pea_changed ||
           sun_result != SUN_UNCHANGED)
        {
            if(rebuild)
            {
                char *card_image = PEA_CARD_IMAGE;

                display_bmp(0, 0, "background1.bmp");

                if(!card_ready)
                {
                    if(access(PEA_CARD_DISABLED_IMAGE, R_OK) == 0)
                        card_image = PEA_CARD_DISABLED_IMAGE;
                    else
                        perror(PEA_CARD_DISABLED_IMAGE);
                }

                display_bmp_white(85, 2, card_image);
                last_card_ready = card_ready;
            }
            else
                buffer_clear();

            if(rebuild || sun != last_sun)
            {
                display_square(20, 75, 3 * W, H, 0xE8E4A7);
                display_num_3(20, 75, sun, 0x000000);
                last_sun = sun;
            }

            for(int i = 0; i < 9; i++)
            {
                if(!rebuild && state[i] == drawn[i])
                    continue;
                drawn[i] = state[i];
                if(!state[i])
                    continue;

                int x = (grass_x[i] + grass_x[i+1]) / 2;
                int y = (212 + 298) / 2;
                display_bmp_white(x - PLANT_W/2, y - PLANT_H/2,
                                  "wandou1.bmp");
            }

            // 圆形底色覆盖旧图标，白色图标表示点击后执行的操作。
            if(rebuild || playing != last_playing)
            {
                display_circle(MUSIC_X, MUSIC_Y, MUSIC_RADIUS, 0x333333);
                if(playing)
                {
                    display_square(MUSIC_X - 13, MUSIC_Y - 15, 8, 30, 0xFFFFFF);
                    display_square(MUSIC_X + 5, MUSIC_Y - 15, 8, 30, 0xFFFFFF);
                }
                else
                {
                    // 逐行绘制向右的实心三角形。
                    for(int i = -15; i <= 15; i++)
                    {
                        int w = 31 - 2 * abs(i);
                        display_square(MUSIC_X - 10, MUSIC_Y + i, w, 1, 0xFFFFFF);
                    }
                }
                last_playing = playing;
            }
            if(base_changed)
                buffer_save();

            // 僵尸、子弹和阳光都只画在当前帧，不保存到底图里。
            zombie_draw();
            pea_draw();
            sun_draw();
            buffer_show();
        }

        if(!running)
            break;
        usleep(GAME_SCREEN_REFRESH_INTERVAL_MS * 1000u);
    }

    buffer_disable();
    return NULL;
}

int main(void)
{
    int pwm_ok = 0;
    pthread_t t1;

    // 1、初始化显示屏和触摸屏
    if(lcd_init() == -1)
        return -1;
    if(event_init() == -1)
    {
        lcd_end();
        return -1;
    }

    // 蜂鸣器初始化失败不阻止游戏；结果图仍然会显示。
    if(pwm_init() == 0)
    {
        pwm_ok = 1;
        pwm_ctrl(0);
    }
    else
    {
        fprintf(stderr, "蜂鸣器初始化失败，继续运行\n");
    }

    while(1)
    {
        int touch_failed = 0;

        // 2、显示开始界面，等待玩家点击“开始冒险模式”
        if(start_menu_run() == -1)
            break;

        // 3、每次开始新对局前恢复初始状态
        pthread_mutex_lock(&lock);
        memset(grass, 0, sizeof(grass));
        sun_num = GAME_START_SUN;
        music_playing = 1;
        sun_tap.way = OTH;
        sun_tap.x = -1;
        sun_tap.y = -1;
        func_flag = 1;
        game_state = GAME_RESULT_RUNNING;
        timer_stop(&pea_cd);
        pthread_mutex_unlock(&lock);

        if(pwm_ok)
            pwm_ctrl(0);

        // 4、每局启动一次背景音乐，创建显示线程前完成播放器启动。
        music_ctrl(PLAY, "bgm.mp3");
        if(pthread_create(&t1, NULL, display_task, NULL) != 0)
        {
            fprintf(stderr, "显示线程创建失败\n");
            music_ctrl(KILL, NULL);
            break;
        }

        // 5、轻点控制音乐或收集阳光，从卡片拖到草坪种植植物
        while(1)
        {
            struct event p1, p2;
            GameResult current_result;

            get_touch(&p1, &p2);
            if(p1.x == -1 && p1.y == -1 && p2.x == -1 && p2.y == -1)
            {
                touch_failed = 1;
                break;
            }

            pthread_mutex_lock(&lock);
            current_result = game_state;
            pthread_mutex_unlock(&lock);
            // 结果图出现后，任意一次点击都只负责关闭结果并返回开始界面。
            if(current_result != GAME_RESULT_RUNNING)
                break;

            p1 = touch_convert(p1);
            p2 = touch_convert(p2);

            if(p1.x >= 0 && p1.y >= 0 && p2.x >= 0 && p2.y >= 0 &&
               abs(p2.x - p1.x) <= TAP_TOLERANCE &&
               abs(p2.y - p1.y) <= TAP_TOLERANCE)
            {
                // 右上角 60×60 的触摸区域优先处理，不触发阳光收集。
                if(p1.x >= MUSIC_X - 30 && p1.x < MUSIC_X + 30 &&
                   p1.y >= MUSIC_Y - 30 && p1.y < MUSIC_Y + 30)
                {
                    pthread_mutex_lock(&lock);
                    music_playing = !music_playing;
                    int playing = music_playing;
                    pthread_mutex_unlock(&lock);

                    music_ctrl(playing ? CONT : STOP, NULL);
                    continue;
                }

                pthread_mutex_lock(&lock);
                sun_tap = p1;
                pthread_mutex_unlock(&lock);
                continue;
            }

            // 必须从卡片内按下，在草坪内抬起
            if(p1.x < 85 || p1.x >= 148 || p1.y < 2 || p1.y >= 97)
                continue;
            if(p2.x < grass_x[0] || p2.x >= grass_x[9] ||
               p2.y < 212 || p2.y >= 298)
                continue;

            for(int i = 0; i < 9; i++)
            {
                if(p2.x >= grass_x[i+1])
                    continue;

                pthread_mutex_lock(&lock);
                uint64_t now = get_time_ms();
                // 只有真正种下时才会扣阳光并开始卡片冷却。
                if(grass[i] == 0 && pea_card_ready(now))
                {
                    grass[i] = PEA_SHOOTER_HP;
                    sun_num -= PEA_SHOOTER_SUNCOST;
                    timer_start(&pea_cd, now, PEA_CARD_RECHARGE_CD);
                }
                pthread_mutex_unlock(&lock);
                break;
            }
        }

        // 6、先等待显示线程结束，再关闭设备或返回开始界面
        pthread_mutex_lock(&lock);
        func_flag = 0;
        pthread_mutex_unlock(&lock);
        pthread_join(t1, NULL);
        music_ctrl(KILL, NULL);

        if(touch_failed)
            break;
    }

    if(pwm_ok)
    {
        pwm_ctrl(0);
        pwm_end();
    }
    pthread_mutex_destroy(&lock);
    lcd_end();
    event_end();
    return -1;
}

#ifndef GAME_CONFIG_H
#define GAME_CONFIG_H

/*
 * 1-1 简化版的时间、速度和关卡节奏参数，单位见宏名后缀：
 *   _MS          毫秒
 *   _US          微秒
 *   _PX_PER_SEC  像素/秒
 *   _PX          像素
 *
 * 原版参考：1-1 只有一条草坪、5 只普通僵尸；普通僵尸约 4~7 秒走一格，
 * 豌豆射手约 1.4 秒一发，卡片恢复约 7.5 秒，白天天空约 10 秒掉一个阳光。
 * 面向触摸屏和低性能板子，阳光更早、更密、停留更久，首只僵尸更晚出现，
 * 卡片冷却缩短，僵尸移动取原版偏慢的一端再放慢一些。
 */

/* ---------- 主循环 ---------- */
#define GAME_LOOP_SLEEP_US               10000u  /* 每轮主循环休眠，降低 CPU 占用 */
#define GAME_SCREEN_REFRESH_INTERVAL_MS  30u     /* 画面刷新间隔，约 33 帧/秒 */

/* ---------- 屏幕与草坪 ---------- */
#define GAME_SCREEN_WIDTH                800u    /* 显示屏宽度 */
#define GAME_SCREEN_HEIGHT               480u    /* 显示屏高度 */
#define GAME_LAWN_BOTTOM_Y               298u    /* 草坪下边界，僵尸脚底对齐这里 */

/* ---------- 关卡 ---------- */
#define GAME_ZOMBIE_TOTAL_COUNT          5u      /* 原版 1-1 共 5 只普通僵尸 */

/* ---------- 阳光 ---------- */
#define GAME_SUN_FIRST_SPAWN_DELAY_MS    3000u   /* 开局后第一个阳光出现的时间 */
#define GAME_SUN_SPAWN_INTERVAL_MS       7000u   /* 后续阳光生成间隔，原版约 10 秒 */
#define GAME_SUN_LIFETIME_MS             18000u  /* 从生成到消失的总时间，包含下落 */
#define GAME_SUN_FALL_INTERVAL_MS        50u     /* 阳光下落计时器周期 */
#define GAME_SUN_FALL_SPEED_PX_PER_SEC   40u     /* 阳光下落速度 */
#define GAME_SUN_FALL_STEP_PX \
    ((GAME_SUN_FALL_SPEED_PX_PER_SEC * GAME_SUN_FALL_INTERVAL_MS) / 1000u)

/* ---------- 卡片 ---------- */
#define GAME_CARD_COOLDOWN_MS            5000u   /* 原版约 7.5 秒，这里缩短让玩家更从容 */

/* ---------- 豌豆射手 ---------- */
#define GAME_PEA_SHOOT_INTERVAL_MS       1400u   /* 豌豆射手射击间隔 */

/* ---------- 子弹 ---------- */
#define GAME_BULLET_MOVE_INTERVAL_MS     20u     /* 子弹移动计时器周期 */
#define GAME_BULLET_SPEED_PX_PER_SEC     300u    /* 子弹速度 */
#define GAME_BULLET_STEP_PX \
    ((GAME_BULLET_SPEED_PX_PER_SEC * GAME_BULLET_MOVE_INTERVAL_MS) / 1000u)

/* ---------- 僵尸 ---------- */
#define GAME_ZOMBIE_FIRST_SPAWN_DELAY_MS 10000u  /* 第一株豌豆种下后，首只僵尸的延迟 */
#define GAME_ZOMBIE_SPAWN_INTERVAL_MS    4000u   /* 后续僵尸生成的基础间隔 */
#define GAME_ZOMBIE_SPAWN_JITTER_MS      1000u   /* 间隔额外加 0~1000ms 随机抖动 */
#define GAME_ZOMBIE_ANIM_INTERVAL_MS     200u    /* 三帧伪动画每帧切换间隔 */
#define GAME_ZOMBIE_MOVE_INTERVAL_MS     100u    /* 僵尸移动计时器周期 */
#define GAME_ZOMBIE_SPEED_PX_PER_SEC     10u     /* 比原版 4~7 秒/格更慢，约 8.3 秒/格 */
#define GAME_ZOMBIE_MOVE_STEP_PX \
    ((GAME_ZOMBIE_SPEED_PX_PER_SEC * GAME_ZOMBIE_MOVE_INTERVAL_MS) / 1000u)
#define GAME_ZOMBIE_EAT_INTERVAL_MS      1000u   /* 僵尸啃食伤害的结算间隔 */

#endif

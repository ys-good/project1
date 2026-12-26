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

/* ---------- 关卡 ---------- */
#define GAME_ZOMBIE_TOTAL_COUNT          5u      /* 原版 1-1 共 5 只普通僵尸 */
#define GAME_START_SUN                   100     /* 每局开始时的阳光数量 */

/* ---------- 阳光 ---------- */
#define GAME_SUN_VALUE                   25      /* 每次收集获得的阳光 */
#define GAME_SUN_FIRST_SPAWN_DELAY_MS    3000u   /* 开局后第一个阳光出现的时间 */
#define GAME_SUN_SPAWN_INTERVAL_MS       7000u   /* 后续阳光生成间隔，原版约 10 秒 */
#define GAME_SUN_LIFETIME_MS             18000u  /* 未收集时的存活时间，包含下落 */
#define GAME_SUN_COLLECT_DURATION_MS     360u    /* 点击后飞向左上角的时间 */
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
#define GAME_BULLET_SPEED_PX_PER_SEC     270u    /* 子弹速度，约 270 像素/秒 */

/* ---------- 僵尸 ---------- */
#define GAME_ZOMBIE_FIRST_SPAWN_DELAY_MS 15000u  /* 第一只僵尸出现前的准备时间 */
#define GAME_ZOMBIE_SPAWN_INTERVAL_MS    10000u  /* 僵尸生成间隔 */
#define GAME_ZOMBIE_ANIM_INTERVAL_MS     250u    /* 四帧动画切换间隔，四帧正好一秒 */
#define GAME_ZOMBIE_MOVE_INTERVAL_MS     100u    /* 僵尸移动计时器周期 */
#define GAME_ZOMBIE_SPEED_PX_PER_SEC     10u     /* 比原版 4~7 秒/格更慢，约 8.3 秒/格 */
#define GAME_ZOMBIE_MOVE_STEP_PX \
    ((GAME_ZOMBIE_SPEED_PX_PER_SEC * GAME_ZOMBIE_MOVE_INTERVAL_MS) / 1000u)
#define GAME_ZOMBIE_EAT_INTERVAL_MS      1000u   /* 僵尸啃食伤害的结算间隔 */

/* ---------- 结算 ---------- */
#define GAME_RESULT_SETTLE_DELAY_MS      500u    /* 胜负事件触发后延迟结算的时间 */
#define GAME_RESULT_BEEP_MS              100u    /* 每一声 "di" 的时长 */
#define GAME_RESULT_WIN_GAP_MS           100u    /* 成功：两声之间的间隔 */
#define GAME_RESULT_WIN_TAIL_MS          300u    /* 成功：最后一声后的静默 */
#define GAME_RESULT_LOSE_GAP_MS          200u    /* 失败：每两声之间的间隔 */
#define GAME_RESULT_LOSE_TAIL_MS         100u    /* 失败：最后一声后的静默 */

#endif

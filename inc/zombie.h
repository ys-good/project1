#ifndef ZOMBIE_H
#define ZOMBIE_H

#include <stdint.h>
#include "game_config.h"

/* 三帧僵尸素材，路径和帧数集中在这里，换图只改这里。 */
#define ZOMBIE_FRAME_COUNT 3
#ifndef ZOMBIE_FRAME_PATH_FMT
#define ZOMBIE_FRAME_PATH_FMT "/IOT/dy/jiangshi%d.bmp"
#endif

/* 加载三帧图片，至少成功一帧才返回 0。 */
int zombie_init(void);

/* 清空僵尸和计时器，用于重新开始关卡。 */
void zombie_reset(void);

/* 第一株豌豆种下后调用，开始 10 秒后的首只僵尸生成。 */
void zombie_begin(uint64_t now);

/* 每轮主循环调用；有僵尸生成/移动/换帧时返回 1。 */
int zombie_update(uint64_t now);

/* 把当前所有僵尸画到 800×480 的 32 位画布上。 */
void zombie_draw(int *canvas);

#endif

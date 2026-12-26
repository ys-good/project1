#ifndef _MUSIC_H_
#define _MUSIC_H_

#include <stddef.h>

#define PLAY 1  // 循环播放
#define STOP 2  // 暂停
#define CONT 3  // 继续
#define KILL 4  // 结束播放并回收播放器进程

/*
 * 由主线程调用，依赖开发板上的 madplay。
 * music_ctrl(PLAY, "bgm.mp3");  // 播放中或暂停时重复 PLAY 不会再开一个播放器
 * music_ctrl(STOP, NULL);
 * music_ctrl(CONT, NULL);
 * music_ctrl(KILL, NULL);       // 退出游戏或换歌前调用
 */
void music_ctrl(int ctrl_no, const char *mp3_file);

#endif

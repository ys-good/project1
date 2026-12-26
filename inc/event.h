#ifndef __EVENT_H__   // 固定格式 XXXX 就是 xxxx.h 的大写
#define __EVENT_H__   // 固定格式 XXXX 就是 xxxx.h 的大写
// 相关声明 宏定义,函数声明,类型声明等

struct event        //  自定义类型,保存 点击/滑动
{
    int way;        //  区分是 点击(OTH)/滑动(UP,DOWN,LEFT,RIGHT)
    int x;          //  只有 way == OTH 有意义
    int y;          //  只有 way == OTH 有意义
};

enum DIR{OTH,UP,DOWN,LEFT,RIGHT};   //  枚举方向情况

/*
    event_init:     触摸屏初始化(打开)
    retval:         0 成功,-1 失败
*/
int event_init();

/*
    event_init:   触摸屏清除工作(解映射 + 关闭)
*/
void event_end();

/*
    get_event:    获取实时坐标/方向
    retval:       根据成员变量 WAY 决定是 点击实时坐标/滑动方向
*/
struct event get_event();

/*
    get_touch: 等待手指抬起后，返回一次触摸的起点和终点
    @p1: 按下时的原始坐标
    @p2: 抬起前最后上报的原始坐标
    两个结构体的 way 均为 OTH，读取失败时坐标为 -1。
*/
void get_touch(struct event *p1, struct event *p2);

/*
    event_poll: 非阻塞轮询触摸事件，适合需要同时跑计时器的主循环。
    @p1: 按下时的原始坐标
    @p2: 抬起前最后上报的原始坐标
    retval: 1 完成一次手指抬起事件，0 还没有完整事件，-1 读取失败。
    没有完整事件时 p1/p2 的坐标均为 -1。
*/
int event_poll(struct event *p1, struct event *p2);

#endif              //  固定格式

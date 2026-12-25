#include <stdio.h>
#include <errno.h>
#include <sys/ioctl.h>
#include <stdlib.h>         //	abs 所依赖的 头文件
#include <sys/types.h>	    //	open 所依赖的 头文件
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>	        //	close 所依赖的 头文件
#include <linux/input.h>    //  输入 所依赖的 头文件
#include "event.h"          //	包含自定义头文件

int event_fd = -1;              //  触摸屏的文件描述符

/*
    event_init:     触摸屏初始化(打开)
    retval:         0 成功,-1 失败
*/
int event_init()
{
    //  打开触摸屏文件
    event_fd = open("/dev/input/event0",O_RDWR);    //    读写打开 触摸屏
	if(event_fd == -1)
    {
    	perror("open error");  		//	自动解析错误 
        return -1;
    }
    return 0;           //  打开成功
}
   
/*
    event_init:   触摸屏清除工作(解映射 + 关闭)
*/
void event_end()
{
    //  关闭触摸屏文件
    close(event_fd);
}

/*
    get_event:    获取实时坐标/方向
    retval:       根据成员变量 WAY 决定是 点击实时坐标/滑动方向
*/
struct event get_event()
{
    //  1、操作触摸屏文件 read
    struct event p1 = {OTH,-1,-1};   //  保存进入屏幕时的坐标
    struct event p2 = {OTH,-1,-1};   //  保存离开屏幕时的坐标,默认为点击事件
    struct input_event ev;          //  保存读取到的数据
    while(1)
    {
        int r = read(event_fd,&ev,sizeof(ev));
        if(r == -1)
        {
            perror("read error");  		//	自动解析错误 
            return p1;
        }
        if(ev.type == EV_ABS && ev.code == ABS_X)       //  修改 X 轴坐标
        {
            if(p1.x == -1)              //  自身作为标志位,操作
            {
                p1.x = ev.value;
            }
            p2.x = ev.value;
        }
        else if(ev.type == EV_ABS && ev.code == ABS_Y)  //  修改 Y 轴坐标
        {
            if(p1.y == -1)              //  自身作为标志位,操作
            {
                p1.y = ev.value;
            }
            p2.y = ev.value;
        }
        else if(ev.type == EV_KEY && ev.code == BTN_TOUCH && ev.value == 0)      //  手离开了屏幕
        {
            break;
        }
    }
    // printf("p1: %d,%d\n",p1.x,p1.y);
    // printf("p2: %d,%d\n",p2.x,p2.y);
    //  2、判断是点击/滑动
    if(abs(p2.y - p1.y) <= 40 && abs(p2.x - p1.x) <= 40)    //  认为是点击
    {
        return p2;
    }
    //  3、进行方向分析处理
    if(abs((p2.y - p1.y)/(p2.x - p1.x)) > 1)    //  上/下
    {
        if(p2.y - p1.y > 0)
        {
            printf("DOWN\n");
            p2.way = DOWN;
        }
        else
        {
            printf("UP\n");
            p2.way = UP;  
        }
    }
    else                //  左右
    {
        if(p2.x - p1.x > 0)
        {
            printf("RIGHT\n");
            p2.way = RIGHT;
        }
        else
        {
            printf("LEFT\n");
            p2.way = LEFT; 
        }
    }
    return p2; 
}

void get_touch(struct event *p1, struct event *p2)
{
    if(p1 == NULL || p2 == NULL)
    {
        return;
    }

    struct event start = {OTH, -1, -1};
    struct event last = {OTH, -1, -1};
    struct input_event ev;
    int pressed = 0;
    *p1 = start;
    *p2 = last;

    while(1)
    {
        ssize_t r = read(event_fd, &ev, sizeof(ev));
        if(r < 0 && errno == EINTR)
        {
            continue;
        }
        if(r != sizeof(ev))
        {
            if(r < 0)
            {
                perror("read touch error");
            }
            return;
        }

        // 第一次上报的坐标作为起点，后续移动只更新终点。
        if(ev.type == EV_ABS && ev.code == ABS_X)
        {
            if(start.x == -1) start.x = ev.value;
            last.x = ev.value;
        }
        else if(ev.type == EV_ABS && ev.code == ABS_Y)
        {
            if(start.y == -1) start.y = ev.value;
            last.y = ev.value;
        }
        else if(ev.type == EV_KEY && ev.code == BTN_TOUCH)
        {
            if(ev.value == 0)
            {
                *p1 = start;
                *p2 = last;
                return;
            }
            pressed = 1;
        }
        else if(ev.type == EV_SYN && ev.code == SYN_REPORT && pressed)
        {
            // 按下时，驱动可能省略与上次触摸相同的轴坐标。
            struct input_absinfo axis;
            if(start.x == -1 && ioctl(event_fd, EVIOCGABS(ABS_X), &axis) == 0)
            {
                start.x = last.x = axis.value;
            }
            if(start.y == -1 && ioctl(event_fd, EVIOCGABS(ABS_Y), &axis) == 0)
            {
                start.y = last.y = axis.value;
            }
        }
    }
}

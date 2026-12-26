#include <stdio.h>
#include <errno.h>
#include <sys/ioctl.h>
#include <stdlib.h>         //	abs 所依赖的 头文件
#include <sys/types.h>	    //	open 所依赖的 头文件
#include <sys/stat.h>
#include <sys/select.h>
#include <sys/time.h>
#include <fcntl.h>
#include <unistd.h>	        //	close 所依赖的 头文件
#include <linux/input.h>    //  输入 所依赖的 头文件
#include "event.h"          //	包含自定义头文件

int event_fd = -1;              //  触摸屏的文件描述符

/* 非阻塞触摸接口 event_poll() 的状态。 */
static struct event poll_start = {OTH, -1, -1};
static struct event poll_last = {OTH, -1, -1};
static int poll_pressed;

static void reset_poll_touch(void)
{
    poll_start.way = OTH;
    poll_start.x = -1;
    poll_start.y = -1;
    poll_last.way = OTH;
    poll_last.x = -1;
    poll_last.y = -1;
    poll_pressed = 0;
}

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
    reset_poll_touch();
    return 0;           //  打开成功
}
   
/*
    event_init:   触摸屏清除工作(解映射 + 关闭)
*/
void event_end()
{
    //  关闭触摸屏文件
    close(event_fd);
    reset_poll_touch();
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

/*
    event_poll: 非阻塞轮询触摸事件。
    retval: 1 完成一次手指抬起事件，0 还没有完整事件，-1 读取失败。
    @p1: 按下时的原始坐标
    @p2: 抬起前最后上报的原始坐标
    没有完整事件时，p1/p2 的坐标均为 -1。
*/
int event_poll(struct event *p1, struct event *p2)
{
    struct event empty = {OTH, -1, -1};

    if(p1 == NULL || p2 == NULL)
    {
        return -1;
    }

    *p1 = empty;
    *p2 = empty;

    if(event_fd < 0 || event_fd >= FD_SETSIZE)
    {
        return -1;
    }

    while(1)
    {
        fd_set readfds;
        struct timeval tv = {0, 0};
        struct input_event ev;
        ssize_t r;
        int ready;

        FD_ZERO(&readfds);
        FD_SET(event_fd, &readfds);

        ready = select(event_fd + 1, &readfds, NULL, NULL, &tv);
        if(ready < 0)
        {
            if(errno == EINTR)
            {
                continue;
            }
            perror("select touch error");
            return -1;
        }
        if(ready == 0)
        {
            return 0;
        }

        r = read(event_fd, &ev, sizeof(ev));
        if(r < 0)
        {
            if(errno == EINTR)
            {
                continue;
            }
            if(errno == EAGAIN || errno == EWOULDBLOCK)
            {
                return 0;
            }
            perror("read touch error");
            return -1;
        }
        if(r != sizeof(ev))
        {
            continue;
        }

        if(ev.type == EV_ABS && ev.code == ABS_X)
        {
            if(poll_start.x == -1)
            {
                poll_start.x = ev.value;
            }
            poll_last.x = ev.value;
        }
        else if(ev.type == EV_ABS && ev.code == ABS_Y)
        {
            if(poll_start.y == -1)
            {
                poll_start.y = ev.value;
            }
            poll_last.y = ev.value;
        }
        else if(ev.type == EV_KEY && ev.code == BTN_TOUCH)
        {
            if(ev.value == 0)
            {
                if(poll_start.x != -1 && poll_start.y != -1)
                {
                    *p1 = poll_start;
                    *p2 = poll_last;
                    reset_poll_touch();
                    return 1;
                }
                reset_poll_touch();
            }
            else
            {
                poll_pressed = 1;
            }
        }
        else if(ev.type == EV_SYN && ev.code == SYN_REPORT && poll_pressed)
        {
            struct input_absinfo axis;

            if(poll_start.x == -1 &&
               ioctl(event_fd, EVIOCGABS(ABS_X), &axis) == 0)
            {
                poll_start.x = poll_last.x = axis.value;
            }
            if(poll_start.y == -1 &&
               ioctl(event_fd, EVIOCGABS(ABS_Y), &axis) == 0)
            {
                poll_start.y = poll_last.y = axis.value;
            }
        }
    }
}

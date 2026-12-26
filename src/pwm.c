#include <stdio.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>


int fd_pwm = -1;            // 蜂鸣器文件描述符

/*
    pwm_init:   蜂鸣器初始化,打开蜂鸣器文件
    返回值:     成功返回 0;失败返回 -1
*/
int pwm_init()
{
    fd_pwm = open("/dev/pwm",O_RDWR);   // 读写打开 蜂鸣器
    if(fd_pwm == -1)    // 打开失败
    {
        perror("open pwm error");
        return -1;
    }
    return 0;
}
/*
    pwm_end:    关闭文件
*/
void pwm_end()
{
    close(fd_pwm);
}
/*
    pwm_ctrl:   控制蜂鸣器
    @status:    蜂鸣器状态 响/不响
*/
void pwm_ctrl(char status)
{
    write(fd_pwm,&status,1);
}

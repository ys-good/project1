#include <stdio.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <termios.h>
#include <netdb.h>
#include <stdlib.h>
#include <string.h>

/*
    init_tty:   初始化串口
    @fd:        串口文件描述符
*/
int cgq_fd = -1;
/*
 * init_tty：串口参数配置，无参，使用全局 cgq_fd
 */
void init_tty(void)
{
    struct termios termios_new;
    bzero(&termios_new, sizeof(termios_new));
    cfmakeraw(&termios_new);

    cfsetispeed(&termios_new, B9600);
    cfsetospeed(&termios_new, B9600);

    termios_new.c_cflag |= CLOCAL | CREAD;
    termios_new.c_cflag &= ~CSIZE;
    termios_new.c_cflag |= CS8;
    termios_new.c_cflag &= ~PARENB;
    termios_new.c_cflag &= ~CSTOPB;

    termios_new.c_cc[VTIME] = 10;
    termios_new.c_cc[VMIN] = 1;

    tcflush(cgq_fd, TCIFLUSH);
    if (tcsetattr(cgq_fd, TCSANOW, &termios_new))
    {
        printf("Setting the serial failed!\n");
    }
}
/*
 * cgq_init：打开串口 + 配置
 */
int cgq_init(const char *com)
{
    cgq_fd = open(com, O_RDWR);
    if (cgq_fd == -1)
    {
        perror("open error");
        return -1;
    }
    init_tty();
    return 0;
}
/*
 * cgq_end：关闭串口，无参
 */
void cgq_end(void)
{
    if (cgq_fd >= 0)
    {
        close(cgq_fd);
    }
}

/*
 * cgq_distance：读取距离，无参
 */
int cgq_distance(void)
{
    char cmd = 0x55;
    int r = write(cgq_fd, &cmd, 1);
    if (r != 1)
    {
        return -1;
    }

    char res[2] = {0};
    r = read(cgq_fd, res, 2);
    if (r != 2)
    {
        printf("接收失败, r = %d\n", r);
        return -1;
    }

    int value = (res[0] << 8) | res[1];
    return value;
}

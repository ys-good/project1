#include <stdio.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <termios.h>
#include <stdlib.h>
#include <string.h>

int gy39_fd = -1;

void init_tty_g()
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

    tcflush(gy39_fd, TCIFLUSH);
    if (tcsetattr(gy39_fd, TCSANOW, &termios_new))
    {
        printf("Setting the serial1 failed!\n");
    }
}

int gy39_init(char *com)
{
    gy39_fd = open(com, O_RDWR);
    if (gy39_fd == -1)
    {
        perror("open COM error");
        return -1;
    }
    init_tty_g();
    return 0;
}

void gy39_end()
{
    close(gy39_fd);
}

int get_gy39_Lux()
{
    while (1)
    {
        char cmd[3] = {0xA5, 0x81, 0x26};
        int r = write(gy39_fd, cmd, 3);
        if (r != 3)
            continue;

        char res[9] = {0};
        r = read(gy39_fd, res, 9);
        if (r != 9 || res[0] != 0x5a || res[1] != 0x5a || res[2] != 0x15 || res[3] != 0x04)
            continue;

        int lux_value = res[4] << 24 | res[5] << 16 | res[6] << 8 | res[7];
        return lux_value / 100;
    }
}

int get_gy39_T()
{
    while (1)
    {
        char cmd[3] = {0xA5, 0x82, 0x27};
        int r = write(gy39_fd, cmd, 3);
        if (r != 3)
            continue;

        char res[15] = {0};
        r = read(gy39_fd, res, 15);
        if (r != 15 || res[0] != 0x5a || res[1] != 0x5a || res[2] != 0x45 || res[3] != 0x0a)
            continue;

        int t_value = res[4] << 8 | res[5];
        return t_value / 100;
    }
}

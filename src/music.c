#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <sys/prctl.h>
#include <sys/wait.h>
#include <unistd.h>
#include "music.h"

// 只控制本程序启动的 madplay，-1 表示没有播放器。
static pid_t music_pid = -1;

static void music_start(const char *mp3_file)
{
    if(mp3_file == NULL || mp3_file[0] == '\0')
        return;
    if(access(mp3_file, R_OK) == -1)
    {
        perror(mp3_file);
        return;
    }

    pid_t parent = getpid();
    music_pid = fork();
    if(music_pid == -1)
    {
        perror("fork madplay");
        return;
    }
    if(music_pid > 0)
        return; // 主程序继续运行，下面的代码只在子进程中执行。

    // 即使主程序被 Ctrl+C 中断，播放器也会随之退出。
    if(prctl(PR_SET_PDEATHSIG, SIGKILL, 0L, 0L, 0L) == -1)
    {
        perror("prctl madplay");
        _exit(1);
    }
    // 防止主程序在 fork 和设置退出信号之间已经结束。
    if(getppid() != parent)
        _exit(1);

    // -Q 静默播放，-r 循环，-a 3 增益 3 dB。
    execlp("madplay", "madplay", "-Q", "-r", "-a", "3", "--",
           mp3_file, (char *)NULL);
    perror("madplay");
    _exit(127);
}

static void music_reap(int options)
{
    pid_t result;
    do
    {
        result = waitpid(music_pid, NULL, options);
    } while(result == -1 && errno == EINTR);

    if(result == music_pid || (result == -1 && errno == ECHILD))
        music_pid = -1;
}

void music_ctrl(int ctrl_no, const char *mp3_file)
{
    // 播放器可能因文件损坏等原因提前退出，先检查并回收，避免阻塞游戏。
    if(music_pid > 0)
        music_reap(WNOHANG);

    if(ctrl_no == PLAY)
    {
        if(music_pid == -1)
            music_start(mp3_file);
        return;
    }
    if(music_pid <= 0)
        return;

    switch(ctrl_no)
    {
        case STOP:
            if(kill(music_pid, SIGSTOP) == -1)
                perror("pause madplay");
            break;
        case CONT:
            if(kill(music_pid, SIGCONT) == -1)
                perror("resume madplay");
            break;
        case KILL:
            if(kill(music_pid, SIGKILL) == -1 && errno != ESRCH)
            {
                perror("stop madplay");
                break;
            }
            music_reap(0);
            break;
    }
}

#ifndef __GY39_H__
#define __GY39_H__


#define COM1 "/dev/ttySAC1"
#define COM2 "/dev/ttySAC2"
#define COM3 "/dev/ttySAC3"

extern int gy39_fd;

void init_tty();
int gy39_init(char *com);
void gy39_end();
int get_gy39_Lux();
int get_gy39_T();

#endif

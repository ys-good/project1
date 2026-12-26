#ifndef __CGQ_H__
#define __CGQ_H__


#define COM1 "/dev/ttySAC1"
#define COM2 "/dev/ttySAC2"
#define COM3 "/dev/ttySAC3" // 硬件实际接的串口

extern int cgq_fd;

void init_tty(void);
int cgq_init(const char *com);
void cgq_end(void);
int cgq_distance(void);

#endif

#ifndef __PWM_H__
#define __PWM_H__


extern int fd_pwm;

int pwm_init();
void pwm_end();
void pwm_ctrl(char status);

#endif

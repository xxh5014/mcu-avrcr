/*
低速时，不同速度下，获取的速度的周期不同，PID的参数也要做对应的调整
*/
#include "pid_control.h"

////////////PWM Start
#define PID_PERIOD 0.001f
void PID_Init(PID_STRUCT *pid, float kp, float ki, float kd) {
    pid->Kp = kp; //0.3f

    pid->Ki = ki * PID_PERIOD; //180.0f

    pid->error = 0;
    pid->error_prev = 0;

    pid->output = 0;

    pid->min_out = 0;
}

float INC_PI_Calc(PID_STRUCT *pid) {
    float error = pid->error;
    float delta = pid->Kp * (error - pid->error_prev)
          + pid->Ki * error;

    pid->error_prev = error;

    return delta;
}
////////////PWM End
#ifndef __PID_CONTROL_H__
#define __PID_CONTROL_H__

#include "stdint.h"
#ifdef __cplusplus
extern "C" {
#endif

typedef struct{
	float Kp;
	float Ki;
	float Kd;
	
	float target_val;
	float current_val;
	
	
	float max_inc_error;

	float error;
	float error_prev;
	float error_k_1;
	float error_k_2;
	
	float error_acc;
	float period;


	float output;
	float max_out;  
	float min_out;  
} PID_STRUCT;
//extern PID_STRUCT pos_pid_s; 
//extern PID_STRUCT inc_pid_s; 
extern uint8_t pid_chx;

float INC_PI_Calc(PID_STRUCT *pid);
void PID_Init(PID_STRUCT *pid, float kp, float ki, float kd);


#define	INC_PI(KP, KI, ERR, ERR_PRV)	KP * (ERR - ERR_PRV) + KI * ERR

#ifdef __cplusplus
}
#endif

#endif /* __PID_CONTROL_H__ */


/*
不同速度下，获取的速度的周期不同，PID的参数也要做对应的调整

PID算法里，三相直流电机速度计算方式：正常转动：两个霍尔之间的时间间隔
堵转：超过上次的间隔后，计算堵转时间间隔
来回振动：反转时，速度默认是0，再正转时，速度默认还是接近0，只有两次都是正转，第二次的间隔才是可用.



优化：霍尔读取引脚，最好是012这样的PIN顺序引脚，这样读霍尔值就可以直接读整个Motor1_HX_GPIO_Port，不用移位操作，
还可以采用另外一种方案，利用定时器的异或操作，来实现霍尔值的读取。
*/

#include "bldc.h"
#include "foc.h"
#include "math.h"
#include "stm32f1xx_hal_gpio.h"
#include "usart.h"
#include "pid_control.h"
#include "adc.h"
#include "embedfire.h"
#include "as5600.h"
#include <stdint.h>

#define SELF_LOCK_EVERY_STEP_DUTY_1 60
#define SELF_LOCK_EVERY_STEP_DUTY_2 130
#define SELF_LOCK_EVERY_STEP_DUTY_3 220
#define SELF_LOCK_EVERY_STEP_DUTY_4 330
#define SELF_LOCK_EVERY_STEP_DUTY_5 450
#define SELF_LOCK_EVERY_STEP_DUTY 100

#define STALL_HALL_SPEED_CNT	0x7FFF0000


void run_bldc_6step(BLDC_STRUCT *p_bldc);

BLDC_STRUCT bldc_s_n[MOTOR_NUMBER];


#define READ_M0H1()		((Motor1_H1_GPIO_Port->IDR & Motor1_H1_Pin)>0)//从Cortex-M4开始，ARM引入了 CSET 指令，专门用来将条件比较的结果（==0、>0、<0）直接转换为 0 或 1，不需要任何分支判断。
#define READ_M0H2()		((Motor1_H2_GPIO_Port->IDR & Motor1_H2_Pin)?4:0)//READ_M1H2() << 2
#define READ_M0H3()		(((Motor1_H3_GPIO_Port->IDR & Motor1_H3_Pin)>0)<<1)//READ_M1H3() << 1

#define READ_M1H1()		((Motor2_H1_GPIO_Port->IDR & Motor2_H1_Pin)>0)//从Cortex-M4开始，ARM引入了 CSET 指令，专门用来将条件比较的结果（==0、>0、<0）直接转换为 0 或 1，不需要任何分支判断。
#define READ_M1H2()		((Motor2_H2_GPIO_Port->IDR & Motor2_H2_Pin)?4:0)//READ_M2H2() << 2
#define READ_M1H3()		(((Motor2_H3_GPIO_Port->IDR & Motor2_H3_Pin)>0)<<1)//READ_M2H3() << 1

#define READ_MXH1(X)  READ_M##X##H1()
#define READ_MXH2(X)  READ_M##X##H2()
#define READ_MXH3(X)  READ_M##X##H3()

#define GET_HALL(X)   (READ_MXH1(X)) | (READ_MXH2(X)) | (READ_MXH3(X))

static inline uint8_t read_m1_hall(void) {
    //uint16_t idr_c = GPIOC->IDR; read hard bus need more cpu clock
    //uint16_t idr_a = GPIOA->IDR; read hard bus need more cpu clock
	return  GET_HALL(MOTOR_N1);
}
static inline uint8_t read_m2_hall(void) {
    //uint16_t idr_c = GPIOC->IDR; read hard bus need more cpu clock
    //uint16_t idr_b = GPIOB->IDR; read hard bus need more cpu clock
	return  GET_HALL(MOTOR_N2);
}

void read_hall_port(uint8_t motor_x) {
	switch(motor_x) {
		case MOTOR_N1:{
			bldc_s_n[MOTOR_N1].step_hall = read_m1_hall();
		} break;
		case MOTOR_N2:{
			bldc_s_n[MOTOR_N2].step_hall = read_m2_hall();
		} break;
	}
}

void set_step_speed(uint8_t n, float speed, int32_t run_step) {
	bldc_s_n[n].run_step = run_step;
	set_speed_target(&bldc_s_n[n], speed);
	bldc_s_n[n].positon_self_lock = 0;
	bldc_s_n[n].cold_start_up = 0;
}
void stop_motor(uint8_t motor_n, uint8_t disable) {
	bldc_s_n[motor_n].run_step = 0;
	bldc_s_n[motor_n].target_speed = 0;
	bldc_s_n[motor_n].speed_target_cnt = 0;
	bldc_s_n[motor_n].over_tuning_duty = 0;
	bldc_s_n[motor_n].disable = disable;
}
void handle_angle_sensor_ms(uint8_t motor_n) {//monitor every millisecond
	int8_t i8a;
	if(bldc_s_n[motor_n].i2c_get_period) {
		bldc_s_n[motor_n].i2c_get_period--;
	}
	i8a = AS5600_Get_Angle(motor_n);
	if(i8a>0) {
		bldc_s_n[motor_n].i2c_get_period = 105;
	} else if(!bldc_s_n[motor_n].i2c_get_period) {
		//myprint(SERIAL_N_DEBUG, "Error  i2c%d-(S%d)\r\n", 
		//	motor_n+1, *bldc_s_n[motor_n].i2c_state);
		bldc_s_n[motor_n].i2c_get_period = 100;
		bldc_s_n[motor_n].alert = ALERT_ANGLE;
		restart_get(motor_n, 1);
	}
}
uint8_t check_stall(uint8_t motor_n) {
	return 0;
}
void monitor_motor_current(uint8_t motor_n) {
	int i;
	uint32_t u32a;
	uint8_t u8;
	u32a = get_adc_avrg(bldc_s_n[motor_n].current_adci);
	u32a >>= 2;

	if(u32a<256) bldc_s_n[motor_n].current = u32a;
	else bldc_s_n[motor_n].current = 255;
	
	
	u8 = (bldc_s_n[motor_n].current_avrg_index++)%CURRENT_AVRG_SIZE;//current_avrg[CURRENT_AVRG_SIZE];
	bldc_s_n[motor_n].current_avrg[u8] = bldc_s_n[motor_n].current;
	u32a = 0;
	for(i=0; i<CURRENT_AVRG_SIZE; i++) {
		u32a += bldc_s_n[motor_n].current_avrg[i];
	}
	u32a /= CURRENT_AVRG_SIZE;
	if(u32a>160) {//95≈1.4A 250
		bldc_s_n[motor_n].disable = 1;
		bldc_s_n[motor_n].alert = ALERT_EXCESSIVE_MOTOR_CURRENT;
		stop_motor(motor_n, bldc_s_n[motor_n].disable);
	}
}
void low_speed_over_tuning(BLDC_STRUCT *p_bldc) {//10ms
	if(p_bldc->actual_speed > p_bldc->speed_target_ht) {
		if(p_bldc->f_duty > p_bldc->over_tuning_duty) p_bldc->f_duty *= 0.93;
	}
	if(p_bldc->actual_speed < p_bldc->speed_target_lt) {
		if(p_bldc->f_duty < p_bldc->over_tuning_duty) p_bldc->f_duty *= 1.03;
	}
}
void set_speed_target(BLDC_STRUCT *p_bldc, float speed) {
	float f_temp;
	p_bldc->cmd_speed = speed;
	p_bldc->target_speed = speed;
	p_bldc->target_speed_temp = p_bldc->target_speed;
	f_temp = p_bldc->target_speed;
	f_temp = HALL_PERIOD_SIZE/f_temp;
	p_bldc->speed_target_cnt = round(f_temp);


	float kp, ki;
	if(p_bldc->target_speed >= 10) {
		kp = 0.32;
		ki = 200;
		p_bldc->speed_target_ht = p_bldc->target_speed * 1.33;
		p_bldc->speed_target_lt = p_bldc->target_speed * 0.6;
	} else if(p_bldc->target_speed >= 3) {
		kp = 0.3;
		ki = 180;
		p_bldc->speed_target_ht = p_bldc->target_speed * 1.3;
		p_bldc->speed_target_lt = p_bldc->target_speed * 0.55;
	} else {
		kp = 0.26;
		ki = 120;
		p_bldc->speed_target_ht = p_bldc->target_speed * 1.25;
		p_bldc->speed_target_lt = p_bldc->target_speed * 0.5;
	}
	PID_Init(&(p_bldc->speed_pid_s), kp, ki, 0.0f);
}

void disable_all_motor() {
	uint8_t motor_n;
	for(motor_n=0; motor_n<MOTOR_NUMBER; motor_n++) {
		*bldc_s_n[motor_n].gt_w1_bsrr = bldc_s_n[motor_n].W1_RESET;
		*bldc_s_n[motor_n].gt_w2_bsrr = bldc_s_n[motor_n].W2_RESET;
		*bldc_s_n[motor_n].gt_w3_bsrr = bldc_s_n[motor_n].W3_RESET;
		bldc_s_n[motor_n].pwm_tim->Instance->CCR1 = 0;
		bldc_s_n[motor_n].pwm_tim->Instance->CCR2 = 0;
		bldc_s_n[motor_n].pwm_tim->Instance->CCR3 = 0;
	}
}


uint32_t timer_10ms, timer_5ms, timer_30ms, timer_100ms, timer_600ms, timer_1000ms, timer_2000ms;
uint8_t run_record;
uint16_t break_duty;
uint8_t prev_hall;

/////////////SVPWM  Start//////////////
void run_bldc_foc(uint32_t tick_ms, BLDC_STRUCT *p_bldc) {
	int i;
	FOC_STRUCT *pfocs = &(p_bldc->focs);
	uint8_t step_hall = p_bldc->step_hall;
	
	if(tick_ms) {
		if(pfocs->calib_s.calib_angle) {
			foc_calib(tick_ms, pfocs, step_hall);
			SVPWM_Update(&(p_bldc->focs),
				(uint32_t *)p_bldc->w1_duty, (uint32_t *)p_bldc->w2_duty, (uint32_t *)p_bldc->w3_duty);
		}

		timer_10ms += tick_ms;
		if(timer_10ms>=10) {
			*p_bldc->gt_w1_bsrr = p_bldc->W1_SET;
			*p_bldc->gt_w2_bsrr = p_bldc->W2_SET;
			*p_bldc->gt_w3_bsrr = p_bldc->W3_SET;

			if(!pfocs->calib_s.calib_angle) {
				//double radian = fmod(pfocs->radian, RADIAN_AMX);
				double angle = pfocs->radian * 57.2957795f;// 180➗π
				double calib_angle_max = pfocs->calib_s.hrr[step_hall].max * 57.2957795f;// 180➗π
				double calib_angle_min = pfocs->calib_s.hrr[step_hall].min * 57.2957795f;// 180➗π
				double radian_limit_max = pfocs->radian_limit_max * 57.2957795f;// 180➗π
				double start_angle =pfocs->calib_s.hrr[step_hall].min + pfocs->calib_s.diff_radian;
				start_angle *= 57.2957795f;// 180➗π
				double diff = pfocs->calib_s.diff_radian * 57.2957795f;// 180➗π
				//myprint(SERIAL_N_DEBUG, (char *)"%d   %.3f   %.3f - %.3f  limit:%.3f  start:%.3f  diff:%.3f\r\n", 
				//	step_hall, angle, calib_angle_min, calib_angle_max, radian_limit_max, start_angle, diff);
			}

			timer_10ms = 0;
		}

		timer_100ms += tick_ms;
		if(timer_100ms>=100) {
			timer_100ms = 0;

			//double ys = fmod(pfocs->radian, RADIAN_AMX);

			//bldc_s_n[MOTOR_N1].radian_buf[step_hall];
			//myprint(SERIAL_N_DEBUG, (char *)"1-%.2f | 3-%.2f | 2-%.2f | 6-%.2f | 4-%.2f | 5-%.2f\r\n"
			//		, bldc_s_n[MOTOR_N1].radian_buf[1],bldc_s_n[MOTOR_N1].radian_buf[3]
			//		,bldc_s_n[MOTOR_N1].radian_buf[2],bldc_s_n[MOTOR_N1].radian_buf[6]
			//		,bldc_s_n[MOTOR_N1].radian_buf[4],bldc_s_n[MOTOR_N1].radian_buf[5]);
			//myprint(SERIAL_N_DEBUG, (char *)"step_hall:%d, %0.3f\r\n", 
			//	bldc_s_n[MOTOR_N1].step_hall, angle);
		}

		timer_1000ms += tick_ms;
		if(timer_1000ms>1000) {//adc_conv_cplt_callback:184-185
			timer_1000ms = 0;
			
			//myprint(SERIAL_N_DEBUG, (char *)"speed:%d\r\n", 
			//	p_bldc->hall_tick_period);
				//一秒打印一次速度值
		}
	}

	if(p_bldc->hall_status) {
		step_hall = p_bldc->hall_status;
		p_bldc->hall_status = 0;

		float max_angle = pfocs->radian_limit_max * 57.2957795f;// 180➗π
		double calib_angle_max = pfocs->calib_s.hrr[step_hall].max * 57.2957795f;// 180➗π
		double calib_angle_min = pfocs->calib_s.hrr[step_hall].min * 57.2957795f;// 180➗π
		double angle = p_bldc->radian_buf[step_hall] * 57.2957795f;// 180➗π
		double angle2 = pfocs->radian * 57.2957795f;// 180➗π
		//p_bldc->radian_buf[step_hall] = pfocs->radian;

		//myprint(SERIAL_N_DEBUG, (char *)"step_hall:%d, %0.3f | %.3f  |  %.3f - %.3f | %.3f |\r\n", 
		//	step_hall, angle, angle2, calib_angle_min, calib_angle_max, max_angle);
	}

	if(p_bldc->focs_period_cnt) {
		uint32_t focs_period_cnt = p_bldc->focs_period_cnt;
		p_bldc->focs_period_cnt = 0;

		if(pfocs->calib_s.calib_angle == 0) {
			pfocs->Uq = 0.13f;
			pfocs->speed = 0.007f;
			focs_period_cnt = 1;
			float acc_radian = focs_period_cnt * (pfocs->speed);
			pfocs->radian += acc_radian;
			//if(pfocs->radian >= RADIAN_AMX) {
			//	pfocs->radian -= RADIAN_AMX;
				//if(pfocs->radian_limit_max>=RADIAN_AMX) pfocs->radian_limit_max -= RADIAN_AMX;
			//}

			if(pfocs->radian > pfocs->radian_limit_max) pfocs->radian = pfocs->radian_limit_max;
			//if(pfocs->radian < pfocs->radian_limit_max) {
			//	pfocs->radian += acc_radian;//pfocs->speed;
			//}
			SVPWM_Update(&(p_bldc->focs),
				(uint32_t *)p_bldc->w1_duty, (uint32_t *)p_bldc->w2_duty, (uint32_t *)p_bldc->w3_duty);
		}
	}
	pfocs->speed += pfocs->accel;
	if(pfocs->speed > pfocs->speed_max) {
		pfocs->speed = pfocs->speed_max;
	}
}
/////////////SVPWM  End//////////////

void run_bldc_6step(BLDC_STRUCT *p_bldc) {
	uint8_t run_hall_n;
	uint16_t duty;
	switch(p_bldc->cmd_run_dir) {
		case CMD_RUN_CW:{
			//duty = p_bldc->duty;
			run_hall_n = p_bldc->step_hall;
			break;
		} break;
		case CMD_RUN_CCW:{
			//duty = p_bldc->duty;
			run_hall_n = 7-p_bldc->step_hall;
			break;
		} break;

		case CMD_RUN_STOP:{
			duty = p_bldc->breake_duty;
			//duty = 3580;
			run_hall_n = 7;
			p_bldc->run_step = 0;
		} break;
	}
	switch(run_hall_n) {
		case 1:{
			*p_bldc->w1_duty = 0;
			*p_bldc->gt_w1_bsrr = p_bldc->W1_RESET;

			*p_bldc->w3_duty = 0;
			*p_bldc->gt_w3_bsrr = p_bldc->W3_SET;

			*p_bldc->w2_duty = p_bldc->duty;
			*p_bldc->gt_w2_bsrr = p_bldc->W2_SET;
		} break;
		case 3:{
			*p_bldc->w3_duty = 0;
			*p_bldc->gt_w3_bsrr = p_bldc->W3_RESET;

			*p_bldc->w1_duty = 0;
			*p_bldc->gt_w1_bsrr = p_bldc->W1_SET;

			*p_bldc->w2_duty = p_bldc->duty;
			*p_bldc->gt_w2_bsrr = p_bldc->W2_SET;
		} break;
		case 2:{
			*p_bldc->w2_duty = 0;
			*p_bldc->gt_w2_bsrr = p_bldc->W2_RESET;

			*p_bldc->w1_duty = 0;
			*p_bldc->gt_w1_bsrr = p_bldc->W1_SET;

			*p_bldc->w3_duty = p_bldc->duty;
			*p_bldc->gt_w3_bsrr = p_bldc->W3_SET;
		} break;
		case 6:{
			*p_bldc->w1_duty = 0;
			*p_bldc->gt_w1_bsrr = p_bldc->W1_RESET;
			
			*p_bldc->w2_duty = 0;
			*p_bldc->gt_w2_bsrr = p_bldc->W2_SET;

			*p_bldc->w3_duty = p_bldc->duty;
			*p_bldc->gt_w3_bsrr = p_bldc->W3_SET;
		} break;
		case 4:{
			*p_bldc->w3_duty = 0;
			*p_bldc->gt_w3_bsrr = p_bldc->W3_RESET;

			*p_bldc->w2_duty = 0;
			*p_bldc->gt_w2_bsrr = p_bldc->W2_SET;

			*p_bldc->w1_duty = p_bldc->duty;
			*p_bldc->gt_w1_bsrr = p_bldc->W1_SET;
		} break;
		case 5:{
			*p_bldc->w2_duty = 0;
			*p_bldc->gt_w2_bsrr = p_bldc->W2_RESET;

			*p_bldc->w3_duty = 0;
			*p_bldc->gt_w3_bsrr = p_bldc->W3_SET;

			*p_bldc->w1_duty = p_bldc->duty;
			*p_bldc->gt_w1_bsrr = p_bldc->W1_SET;
		} break;
		case 0:{
			*p_bldc->w1_duty = duty;
			*p_bldc->gt_w1_bsrr = p_bldc->W1_RESET;

			*p_bldc->w2_duty = duty;
			*p_bldc->gt_w2_bsrr = p_bldc->W2_RESET;

			*p_bldc->w3_duty = duty;
			*p_bldc->gt_w3_bsrr = p_bldc->W3_RESET;
		} break;
		case 7:{
			*p_bldc->w1_duty = duty;
			*p_bldc->gt_w1_bsrr = p_bldc->W1_SET;

			*p_bldc->w2_duty = duty;
			*p_bldc->gt_w2_bsrr = p_bldc->W2_SET;

			*p_bldc->w3_duty = duty;
			*p_bldc->gt_w3_bsrr = p_bldc->W3_SET;
		}
	}
}

void run_bldc(uint32_t tick_arg) {
	if(tick_arg) {

		for(int motor_n=0; motor_n<MOTOR_NUMBER; motor_n++) {
			BLDC_STRUCT *p_bldc = bldc_s_n + motor_n;
			
			if(p_bldc->hall_dir) {
				int8_t hall_dir = p_bldc->hall_dir;
				p_bldc->hall_dir = 0;
				p_bldc->hall_tim_cnt_period = p_bldc->hall_tim_cnt - p_bldc->hall_tim_cnt_prev;

				p_bldc->hall_tick_period = p_bldc->hall_tick - p_bldc->hall_tick_prev;
				p_bldc->hall_tick_prev = p_bldc->hall_tick;
				
				if(hall_dir < CMD_RUN_STOP) {
					if(p_bldc->cmd_run_dir > CMD_RUN_STOP) {
						p_bldc->hall_speed_cnt = STALL_HALL_SPEED_CNT;
						p_bldc->hall_tick_period = -p_bldc->hall_tick_period;
					} else p_bldc->hall_speed_cnt = p_bldc->hall_tim_cnt_period;
				} else if(hall_dir > CMD_RUN_STOP) {
					if(p_bldc->cmd_run_dir < CMD_RUN_STOP) {
						p_bldc->hall_speed_cnt = STALL_HALL_SPEED_CNT;
						p_bldc->hall_tick_period = -p_bldc->hall_tick_period;
					} else p_bldc->hall_speed_cnt = p_bldc->hall_tim_cnt_period;
				} else if(p_bldc->hall_speed_cnt < STALL_HALL_SPEED_CNT)p_bldc->hall_speed_cnt += p_bldc->hall_tim_cnt_period;
				
				
				int32_t cnt_temp = p_bldc->hall_speed_cnt;
				if(p_bldc->hall_speed_cnt_prev == STALL_HALL_SPEED_CNT) {
					cnt_temp += p_bldc->hall_speed_cnt_prev;	
					cnt_temp >>= 1;
					if(cnt_temp < 0) cnt_temp = 0x7FFFFFFF;//Because: cnt_temp >>= 1, This will never happen.
				}
				p_bldc->hall_speed_cnt_prev = p_bldc->hall_speed_cnt;
				p_bldc->hall_speed_cnt_copy = cnt_temp;

				if(cnt_temp) p_bldc->actual_speed = HALL_PERIOD_SIZE/cnt_temp;
				else p_bldc->actual_speed = HALL_PERIOD_SIZE;
			} else {
				uint32_t hall_period_ms = uwTick - p_bldc->hall_tick;
				if(hall_period_ms >= 320) {
					//hall_period_ms = 1000000;
					if(hall_period_ms>1000) hall_period_ms = 1000;
					hall_period_ms *= 200;
					p_bldc->actual_speed = HALL_PERIOD_SIZE/hall_period_ms;
					
				} else if(p_bldc->hall_speed_cnt_copy >= 0) {
					uint16_t hall_period_tim_cnt = p_bldc->hall_tim->Instance->CNT;
					hall_period_tim_cnt -= p_bldc->hall_tim_cnt;

					if(hall_period_tim_cnt > p_bldc->hall_speed_cnt_copy) {
						p_bldc->actual_speed = HALL_PERIOD_SIZE/hall_period_tim_cnt;
					}
					//embedfire_send_actual_val(0x01, hall_period_tim_cnt);
				}
			}

			if(p_bldc->target_speed>1) {
				p_bldc->cmd_run_dir = CMD_RUN_CW;
				#define START_OFF_TICK_CNT 500
				if((p_bldc->start_off_tick_cnt>=START_OFF_TICK_CNT) || (p_bldc->actual_speed >= p_bldc->target_speed)) {
					p_bldc->speed_pid_s.error = p_bldc->target_speed - p_bldc->actual_speed;
					p_bldc->f_duty += INC_PI_Calc(&p_bldc->speed_pid_s);
					//p_bldc->f_duty = 300;
					if(p_bldc->f_duty>p_bldc->max_duty)p_bldc->f_duty = p_bldc->max_duty;
					else if(p_bldc->f_duty<0)p_bldc->f_duty = 0;

					if(p_bldc->start_off_tick_cnt < START_OFF_TICK_CNT)
						p_bldc->start_off_tick_cnt = START_OFF_TICK_CNT;

					p_bldc->duty = p_bldc->f_duty;
					if(*p_bldc->w1_duty)*p_bldc->w1_duty = p_bldc->duty;
					if(*p_bldc->w2_duty)*p_bldc->w2_duty = p_bldc->duty;
					if(*p_bldc->w3_duty)*p_bldc->w3_duty = p_bldc->duty;

					if(p_bldc->actual_speed < p_bldc->speed_target_lt) {
						read_hall_port(motor_n);
						run_bldc_6step(p_bldc);
					}
				} else {
					p_bldc->f_duty += (p_bldc->target_speed*0.08);
					p_bldc->duty = p_bldc->f_duty;
					read_hall_port(motor_n);
					run_bldc_6step(p_bldc);
				}
				p_bldc->start_off_tick_cnt += tick_arg;



			} else {
				p_bldc->f_duty = 0;
				p_bldc->duty = 0;
				p_bldc->cmd_run_dir = CMD_RUN_STOP;
				p_bldc->start_off_tick_cnt = 0;
				run_bldc_6step(p_bldc);
			}
			//myprint(SERIAL_N_DEBUG, (char *)"%0.1f   %0.1f   %d,  %.1f\r\n", p_bldc->target_speed, p_bldc->actual_speed, mark, p_bldc->f_duty);


			//p_bldc->f_duty = 0;
			//if(p_bldc->f_duty>MAX_DUTY)p_bldc->f_duty = MAX_DUTY;
			//else if(p_bldc->f_duty<0)p_bldc->f_duty=0;

			//p_bldc->duty = 120;//100;//
		}

		timer_5ms += tick_arg;
		if(timer_5ms>=5) {
			BLDC_STRUCT *p_bldc = bldc_s_n+MOTOR_N2;
			//embedfire_send_actual_val(0x02, p_bldc->duty);
			//embedfire_send_actual_val(0x01, p_bldc->actual_speed);//actual_speed //hall_speed_cnt
			timer_5ms = 0;
		}

		timer_10ms += tick_arg;
		if(timer_10ms>=10) {
			//bldc_s_n[MOTOR_N1].step_hall = GET_HALL(MOTOR_N1);
			//bldc_s_n[MOTOR_N2].step_hall = GET_HALL(MOTOR_N2);

			for(int motor_n=0; motor_n<MOTOR_NUMBER; motor_n++) {
				BLDC_STRUCT *p_bldc = bldc_s_n+motor_n;
				
				if(p_bldc->target_speed<p_bldc->cmd_speed) {
					float ftemp = p_bldc->target_speed+p_bldc->cmd_speed*0.02;
					if(ftemp > p_bldc->cmd_speed) ftemp = p_bldc->cmd_speed;
					set_speed_target(p_bldc, ftemp);
					//p_bldc->f_duty += 20;
				} else p_bldc->target_speed = p_bldc->cmd_speed;			

				low_speed_over_tuning(p_bldc);

				//run_bldc_6step(p_bldc);
			}
			
			//myprint(SERIAL_N_DEBUG, (char *)"duty:%d(%3.1f) sf:%3.2f(%3.2f) tick:%d cnt:%d, tgt_cnt:%d, step:%d\r\n",
			//	p_bldc->duty, p_bldc->f_duty, p_bldc->speed_filter, p_bldc->actual_speed, p_bldc->hall_tick_period, 
			//	p_bldc->hall_speed_cnt, p_bldc->speed_target_cnt, p_bldc->run_step);//p_bldc->hall_tick  hall_tick_period

				
			//myprint(SERIAL_N_DEBUG, (char *)"duty:%d speed:%3.2f\r\n",
			//	p_bldc->duty, p_bldc->actual_speed);//p_bldc->hall_tick  hall_tick_period


			//myprint(SERIAL_N_DEBUG, (char *)"MD:%d duty:%d speed:%3.2f hall_speed:%d\r\n"
			//	, MAX_DUTY, p_bldc->duty, p_bldc->actual_speed, p_bldc->hall_speed_cnt);
			//if(p_bldc->hall_speed_cnt>10000) {
			//	uint32_t hall_period_ms = uwTick - p_bldc->hall_tick;
			//	myprint(SERIAL_N_DEBUG, (char *)"ms:%d cnt:%d:%d\r\n", hall_period_ms, p_bldc->hall_speed_cnt, p_bldc->hall_speed_cnt_prev);
			//}
			//myprint(SERIAL_N_DEBUG, (char *)"ms:%d cnt:%d:%d\r\n", p_bldc->hall_tick_period, p_bldc->hall_speed_cnt, p_bldc->hall_speed_cnt_prev);
			timer_10ms = 0;
		}

		timer_30ms += tick_arg;
		if(timer_30ms>=30) {
			timer_30ms = 0;
		}

		timer_100ms += tick_arg;
		if(timer_100ms>=100) {

			//myprint(SERIAL_N_DEBUG, (char *)"Max_DUTY:%.1f duty:%d(%3.2f) speed:%3.2f hall_speed:%d\r\n"
			//	,p_bldc->speed_pid_s.max_out, p_bldc->duty, p_bldc->f_duty, p_bldc->actual_speed, p_bldc->hall_speed_cnt);
			//myprint(SERIAL_N_DEBUG, (char *)"MD:%d duty:%d f_d:%4.1f speed:%3.2f hall_speed:%d\r\n"
			//	, MAX_DUTY, p_bldc->duty, p_bldc->f_duty, p_bldc->actual_speed, p_bldc->hall_speed_cnt);
			
			//p_bldc->f_duty = 0.333;
			//myprint(SERIAL_N_DEBUG, (char *)"M%d SPEED-T:%d  SPEED:%.2f  STEP-DI:%d ERROR:%.2f DUTY:%d f_d:%.2f\r\n", 
			//	1, p_bldc->hall_period_cnt, p_bldc->actual_speed, p_bldc->run_step_diff, 
			//	p_bldc->error_k, p_bldc->duty, p_bldc->f_duty);

			timer_100ms = 0;
		}

		timer_1000ms += tick_arg;
		if(timer_1000ms>=1000) {
			//MAX_DUTY
			timer_1000ms = 0;
		}
	}
}
void bldc_handle(uint32_t tick_arg) {
	int i;
	int8_t i8a;
	uint8_t u8, motor_n;
	int32_t i32a, i32b;
	//uint32_t tick_temp;
	uint32_t u32a;
	float f_temp, f_temp2;
	float error_k;
	//float target_speed;
	//float actual_speed;

	//run_bldc_foc(tick_arg, bldc_s_n+MOTOR_N1);
	run_bldc(tick_arg);
	return;
}

void init_bldc() {
	uint8_t motor_n;
	int n;
	float f_temp;
	generate_sin_table();

	bldc_s_n[MOTOR_N1].hall_tim = &htim7;
	bldc_s_n[MOTOR_N1].pwm_tim = &htim1;
	bldc_s_n[MOTOR_N1].pin_w1 = M1_OD_W2_Pin;
	bldc_s_n[MOTOR_N1].W1_SET = M1_OD_W2_Pin;
	bldc_s_n[MOTOR_N1].W1_RESET = ((uint32_t)M1_OD_W2_Pin << 16);
	bldc_s_n[MOTOR_N1].pin_w2 = M1_OD_W1_Pin;
	bldc_s_n[MOTOR_N1].W2_SET = M1_OD_W1_Pin;
	bldc_s_n[MOTOR_N1].W2_RESET = ((uint32_t)M1_OD_W1_Pin << 16);
	bldc_s_n[MOTOR_N1].pin_w3 = M1_OD_W3_Pin;
	bldc_s_n[MOTOR_N1].W3_SET = M1_OD_W3_Pin;
	bldc_s_n[MOTOR_N1].W3_RESET = ((uint32_t)M1_OD_W3_Pin << 16);
	bldc_s_n[MOTOR_N1].gt_w1 = M1_OD_W2_GPIO_Port;
	bldc_s_n[MOTOR_N1].gt_w2 = M1_OD_W1_GPIO_Port;
	bldc_s_n[MOTOR_N1].gt_w3 = M1_OD_W3_GPIO_Port;
	bldc_s_n[MOTOR_N1].gt_w1_bsrr = (uint32_t*)&bldc_s_n[MOTOR_N1].gt_w1->BSRR;
	bldc_s_n[MOTOR_N1].gt_w2_bsrr = (uint32_t*)&bldc_s_n[MOTOR_N1].gt_w2->BSRR;
	bldc_s_n[MOTOR_N1].gt_w3_bsrr = (uint32_t*)&bldc_s_n[MOTOR_N1].gt_w3->BSRR;
	bldc_s_n[MOTOR_N1].w1_duty = &(bldc_s_n[MOTOR_N1].pwm_tim->Instance->CCR2);
	bldc_s_n[MOTOR_N1].w2_duty = &(bldc_s_n[MOTOR_N1].pwm_tim->Instance->CCR3);
	bldc_s_n[MOTOR_N1].w3_duty = &(bldc_s_n[MOTOR_N1].pwm_tim->Instance->CCR1);
	bldc_s_n[MOTOR_N1].position_adci = M1_POSITION_ADCI;
	bldc_s_n[MOTOR_N1].current_adci = M1_CURRENT_ADCI;

	bldc_s_n[MOTOR_N2].hall_tim = &htim7;
	bldc_s_n[MOTOR_N2].pwm_tim = &htim8;
	bldc_s_n[MOTOR_N2].pin_w1 = OD_M2_W2_Pin;
	bldc_s_n[MOTOR_N2].W1_SET = OD_M2_W2_Pin;
	bldc_s_n[MOTOR_N2].W1_RESET = ((uint32_t)OD_M2_W2_Pin << 16);
	bldc_s_n[MOTOR_N2].pin_w2 = OD_M2_W1_Pin;
	bldc_s_n[MOTOR_N2].W2_SET = OD_M2_W1_Pin;
	bldc_s_n[MOTOR_N2].W2_RESET = ((uint32_t)OD_M2_W1_Pin << 16);
	bldc_s_n[MOTOR_N2].pin_w3 = OD_M2_W3_Pin;
	bldc_s_n[MOTOR_N2].W3_SET = OD_M2_W3_Pin;
	bldc_s_n[MOTOR_N2].W3_RESET = ((uint32_t)OD_M2_W3_Pin << 16);
	bldc_s_n[MOTOR_N2].gt_w1 = OD_M2_W2_GPIO_Port;
	bldc_s_n[MOTOR_N2].gt_w2 = OD_M2_W1_GPIO_Port;
	bldc_s_n[MOTOR_N2].gt_w3 = OD_M2_W3_GPIO_Port;
	bldc_s_n[MOTOR_N2].gt_w1_bsrr = (uint32_t*)&bldc_s_n[MOTOR_N2].gt_w1->BSRR;
	bldc_s_n[MOTOR_N2].gt_w2_bsrr = (uint32_t*)&bldc_s_n[MOTOR_N2].gt_w2->BSRR;
	bldc_s_n[MOTOR_N2].gt_w3_bsrr = (uint32_t*)&bldc_s_n[MOTOR_N2].gt_w3->BSRR;
	bldc_s_n[MOTOR_N2].w1_duty = &(bldc_s_n[MOTOR_N2].pwm_tim->Instance->CCR2);
	bldc_s_n[MOTOR_N2].w2_duty = &(bldc_s_n[MOTOR_N2].pwm_tim->Instance->CCR1);
	bldc_s_n[MOTOR_N2].w3_duty = &(bldc_s_n[MOTOR_N2].pwm_tim->Instance->CCR3);
	bldc_s_n[MOTOR_N2].position_adci = M2_POSITION_ADCI;
	bldc_s_n[MOTOR_N2].current_adci = M2_CURRENT_ADCI;

	for(motor_n=0; motor_n<MOTOR_NUMBER; motor_n++) {	
		BLDC_STRUCT *p_bldc = bldc_s_n+motor_n;
		Kalman_Init(&(p_bldc->kf), 0, 1, 0.01, 1);
		*p_bldc->gt_w1_bsrr = p_bldc->W1_RESET;
		*p_bldc->gt_w2_bsrr = p_bldc->W2_RESET;
		*p_bldc->gt_w3_bsrr = p_bldc->W3_RESET;
		
		HAL_TIM_PWM_Start(p_bldc->pwm_tim, TIM_CHANNEL_1);
		HAL_TIM_PWM_Start(p_bldc->pwm_tim, TIM_CHANNEL_2);
		HAL_TIM_PWM_Start(p_bldc->pwm_tim, TIM_CHANNEL_3);

		p_bldc->pwm_tim->Instance->CCR1 = 0;
		p_bldc->pwm_tim->Instance->CCR2 = 0;
		p_bldc->pwm_tim->Instance->CCR3 = 0;
		p_bldc->pwm_tim->Instance->BDTR |= (TIM_BDTR_AOE);
		p_bldc->step_hall = 0;
		p_bldc->duty = 0;
		p_bldc->adc_angle = 0;
		p_bldc->target_speed = 0;
		p_bldc->current_avrg_index = 0;
		p_bldc->hall_cnt = FAULT_ANGLE_HALL_CNT_1;
		p_bldc->run_step = 0;
		p_bldc->run_step_record_index = 0;
		p_bldc->target_hall_cnt = 0;
		p_bldc->disable = 0;
		p_bldc->positon_self_lock = 0;
		p_bldc->f_duty = 0;
		p_bldc->current = 0;
		p_bldc->brake_duration = 0;
		p_bldc->adc_set_hall_cnt = 50;
		p_bldc->idle_angle = 0;
		p_bldc->brake_cushioning = 0;
		p_bldc->delta_hall_cnt = 0;
		p_bldc->run_step_hall_index_cnt = 0;
		p_bldc->cmd_positon_mode = 0;
		p_bldc->hall_status = 0;
		p_bldc->over_tuning_duty = p_bldc->pwm_tim->Instance->ARR*0.3333;
		p_bldc->max_duty = p_bldc->pwm_tim->Instance->ARR*0.9;
		p_bldc->breake_duty = p_bldc->pwm_tim->Instance->ARR;

		for(n=0; n<CURRENT_AVRG_SIZE; n++) {
			p_bldc->current_avrg[n] = 0;
		}
		p_bldc->run_step_record_index = 0;

		//init_pid(motor_n);


		init_as5600_IT2();
		p_bldc->i2c_get_period = 0;
		p_bldc->hall_tick_period = 0;
		p_bldc->hall_tim_cnt_period = 0;

		p_bldc->hall_tim_cnt = -1;
		p_bldc->hall_tim_cnt_prev = 0;

		p_bldc->hall_speed_cnt_copy = -1;

		p_bldc->hall_speed_cnt = p_bldc->hall_tim->Instance->ARR;

		init_foc(&(p_bldc->focs));

		p_bldc->drv_mode = DRIVE_MODE_6STEP;
		set_speed_target(p_bldc, 0);
	}
	bldc_s_n[MOTOR_N1].magnet_angle = &raw1_angle;
	bldc_s_n[MOTOR_N1].i2c_state = &i2c1_state;
	
	bldc_s_n[MOTOR_N2].magnet_angle = &raw2_angle;
	bldc_s_n[MOTOR_N2].i2c_state = &i2c2_state;
	
	read_hall_port(MOTOR_N1);
	read_hall_port(MOTOR_N2);

	bldc_s_n[MOTOR_N1].prev_step_hall = bldc_s_n[MOTOR_N1].step_hall;
	bldc_s_n[MOTOR_N2].prev_step_hall = bldc_s_n[MOTOR_N2].step_hall;

	HAL_NVIC_EnableIRQ(EXTI15_10_IRQn);
	HAL_NVIC_EnableIRQ(EXTI9_5_IRQn);
	HAL_NVIC_EnableIRQ(EXTI4_IRQn);
}

void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin) {
	uint8_t motor_n;
	BLDC_STRUCT *p_bldc;
	
	switch(GPIO_Pin) {
		case Motor1_H1_Pin:
		case Motor1_H2_Pin:
		case Motor1_H3_Pin:{
			motor_n = MOTOR_N1;
			p_bldc = bldc_s_n+motor_n;
			p_bldc->prev_step_hall = p_bldc->step_hall;
			p_bldc->step_hall = GET_HALL(MOTOR_N1);
		} break;

		case Motor2_H1_Pin:
		case Motor2_H2_Pin:
		case Motor2_H3_Pin:{
			motor_n = MOTOR_N2;
			p_bldc = bldc_s_n+motor_n;
			p_bldc->prev_step_hall = p_bldc->step_hall;
			p_bldc->step_hall = GET_HALL(MOTOR_N2);
		} break;

		default: {
			motor_n = MOTOR_NUMBER;
		}
	}

	if(motor_n<MOTOR_NUMBER) {
		uint8_t step_hall = p_bldc->step_hall;
		//serial_tx(SERIAL_N_DEBUG, (uint8_t*)&step_hall, 1);

		p_bldc->hall_tim_cnt_prev = p_bldc->hall_tim_cnt;//防止主程序未来得调用这个就进入了新的中断，导致p_bldc->hall_tim_cnt被覆盖，主程序就无法计算出正确的速度值
		p_bldc->hall_tim_cnt = p_bldc->hall_tim->Instance->CNT;
		p_bldc->hall_tick = uwTick;

		if(p_bldc->drv_mode) {
			CALIB_STRUCT *pcalib_s = &(p_bldc->focs.calib_s);
			FOC_STRUCT *pfocs = &(p_bldc->focs);

			p_bldc->radian_buf[step_hall] = pfocs->radian;

			if(pcalib_s->calib_angle == 0) {
				if(pfocs->radian >= RADIAN_AMX) {
					pfocs->radian -= RADIAN_AMX;
				}
				pfocs->radian_limit_max = pcalib_s->hrr[step_hall].max+0.5236f;//pcalib_s->diff_radian;//+0.02;
			}
		}

		if(p_bldc->prev_step_hall == step_hall) //!!!ISR P1:down,P2:up, same step_hall, but call twice HAL_GPIO_EXTI_Callback,It should only be called once
			return;//!!!ISR P1:down,P2:up, same step_hall, but call twice HAL_GPIO_EXTI_Callback,It should only be called once
		
		if(p_bldc->duty) {
			run_bldc_6step(p_bldc);
		}

		switch(step_hall) {
			case 1:{//451326	6 4 
				p_bldc->hall_status = 1;
				if(p_bldc->prev_step_hall == 5) {
					p_bldc->hall_cnt--;
					p_bldc->run_step++;
					p_bldc->hall_dir = 1;
				} else if(p_bldc->prev_step_hall == 3) {
					p_bldc->hall_cnt++;
					p_bldc->run_step--;
					p_bldc->hall_dir = -1;
				} else p_bldc->hall_dir = 0;
			} break;
			case 2:{//451326 5 8
				p_bldc->hall_status = 2;
				if(p_bldc->prev_step_hall == 3) {
					p_bldc->hall_cnt--;
					p_bldc->run_step++;
					p_bldc->hall_dir = 1;
				} else if(p_bldc->prev_step_hall == 6) {
					p_bldc->hall_cnt++;
					p_bldc->run_step--;
					p_bldc->hall_dir = -1; 
				} else p_bldc->hall_dir = 0;
			} break;
			case 3:{//451326 4 5
				p_bldc->hall_status = 3;
				if(p_bldc->prev_step_hall == 1) {
					p_bldc->hall_cnt--;
					p_bldc->run_step++;
					p_bldc->hall_dir = 1;
				} else if(p_bldc->prev_step_hall == 2) {
					p_bldc->hall_cnt++;
					p_bldc->run_step--;
					p_bldc->hall_dir = -1;
				} else p_bldc->hall_dir = 0;
			} break;
			case 4:{//451326 10 9 
				p_bldc->hall_status = 4;
				if(p_bldc->prev_step_hall == 6) {
					p_bldc->hall_cnt--;
					p_bldc->run_step++;
					p_bldc->hall_dir = 1;
				} else if(p_bldc->prev_step_hall == 5) {
					p_bldc->hall_cnt++;
					p_bldc->run_step--;
					p_bldc->hall_dir = -1;
				} else p_bldc->hall_dir = 0;
			} break;
			case 5:{//451326 9 6
				p_bldc->hall_status = 5;
				if(p_bldc->prev_step_hall == 4) {
					p_bldc->hall_cnt--;
					p_bldc->run_step++;
					p_bldc->hall_dir = 1;
				} else if(p_bldc->prev_step_hall == 1) {
					p_bldc->hall_cnt++;
					p_bldc->run_step--;
					p_bldc->hall_dir = -1;
				} else p_bldc->hall_dir = 0;
			} break;
			case 6:{//451326 8 10
				p_bldc->hall_status = 6;
				if(p_bldc->prev_step_hall == 2) {
					p_bldc->hall_cnt--;
					p_bldc->run_step++;
					p_bldc->hall_dir = 1;
				} else if(p_bldc->prev_step_hall == 4) {
					p_bldc->hall_cnt++;
					p_bldc->run_step--;
					p_bldc->hall_dir = -1;
				} else p_bldc->hall_dir = 0;
			} break;
			default: {
				p_bldc->hall_dir = 0;
			}
		}
	}
}


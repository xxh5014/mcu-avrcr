#ifndef __BLDC_H__
#define __BLDC_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "stdint.h"
#include "tim.h"
#include "pid_control.h"
#include "kalman.h"
#include "foc.h"
#define FAULT_ANGLE_HALL_CNT_1 3600
#define FAULT_ANGLE_HALL_CNT_2 1100
#define FAULT_ANGLE_HALL_CNT_3 -83
#define CURRENT_AVRG_SIZE 300

#define HALL_PERIOD_SIZE 65535.f //100-30000

#define MAX_CURRENT 100

#define MAX_HALL_POSITION_RUN_STEP 2000
#define MAX_HALL_POSITION_ERROR 1

//#define SELF_LOCK_HALL_POSITION_ERROR 6
#define SELF_LOCK_HALL_POSITION_ERROR 6
#define CMD_POSITION_FINISH_STEP_ERROR 3

#define BRAKE_TIME_MS 100

#define M1_STAND_ANGLE 70
#define M2_STAND_ANGLE 90

#define MINI_SPEED_DIFF 20



#define MAX_BRAKE_TIME 10


//////////////////////////////
#define MOTOR_N1 0
#define MOTOR_N2 1
#define MOTOR_NUMBER 2
//////////////////////////////

enum {
	CMD_RUN_CW = 1,
	CMD_RUN_STOP = 0,
	CMD_RUN_CCW = -1,
};

enum {
	RUN_MODE_CW_RELEASE = 0x01,
	RUN_MODE_CCW_RELEASE = 0x03,
	RUN_MODE_LOCK = 0x07,
	
	RUN_MODE_RELEASE = 0x08,
	RUN_MODE_BREAK = 0x09,
};
enum {
	ALERT_MOTOR_STALLING = 0x80,
	ALERT_EXCESSIVE_MOTOR_CURRENT,
	ALERT_ANGLE,
	ALERT_HALL_CNT_ERROR,
};
enum {
	HALL_NO = 0,
	MOTO_INT,
};
enum {
	DRIVE_MODE_6STEP = 0,
	DRIVE_MODE_FOC = 1,
};

typedef enum {
    CTRL_MODE_6STEP = 0,
    CTRL_MODE_SVPWM,
} CTRL_MODE_ENUM;
typedef struct {
	//uint32_t dac_channel;
	//DAC_HandleTypeDef* pdac;
	//COMP_HandleTypeDef* pcomp;
	uint8_t ctrl_mode;
	
	TIM_HandleTypeDef * pwm_tim;
	TIM_HandleTypeDef * hall_tim;



	
	/////////GPIO_OD_STRUCT START
	GPIO_TypeDef* gt_w1;
	__IO uint32_t* gt_w1_bsrr;
	uint16_t pin_w1;
	uint32_t W1_SET;
	uint32_t W1_RESET;

	GPIO_TypeDef* gt_w2;
	__IO uint32_t* gt_w2_bsrr;
	uint16_t pin_w2;
	uint32_t W2_SET;
	uint32_t W2_RESET;

	GPIO_TypeDef* gt_w3;
	__IO uint32_t* gt_w3_bsrr;
	uint16_t pin_w3;
	uint32_t W3_SET;
	uint32_t W3_RESET;
	/////////GPIO_OD_STRUCT END





	float f_duty;
	uint16_t duty;
	uint16_t max_duty;
	uint16_t over_tuning_duty;
	uint16_t breake_duty;
	__IO uint32_t *w1_duty;
	__IO uint32_t *w2_duty;
	__IO uint32_t *w3_duty;

	volatile int8_t hall_dir;
	volatile int8_t cmd_run_dir;
	
	int8_t run_mode_rot_duration;
	volatile int32_t run_step;
	uint32_t run_step_record_index;
	int32_t run_step_2;
	uint32_t start_off_tick_cnt;
	
	int32_t delta_hall_cnt;//202511211816
	
	uint16_t run_timer_ms;
	uint16_t hall_status;
	uint8_t pid_hall_status_update;
	volatile int32_t  hall_cnt;
	int32_t max_hall_cnt;
	int32_t target_hall_cnt;
	int32_t cmd_hall_cnt;
	int32_t hall_error_acc_cnt;
	
	int32_t abs_angle;
	uint32_t adc_angle;
	uint32_t positon_self_lock;
	//uint8_t set_speed_avrg;
	float cmd_speed;
	float target_speed;
	float target_speed_temp;
	uint32_t speed_target_cnt;
	uint32_t speed_target_cnt_temp;
	float actual_speed;
	float kf_speed;
	float speed_target_ht;
	float speed_target_lt;
	
	volatile int32_t error_step;
	
	uint8_t current_avrg_index;
	uint8_t current_avrg[CURRENT_AVRG_SIZE];
	//uint8_t current;
	
	//uint8_t stall_status;
	volatile uint8_t step_hall;
	uint32_t prev_step_hall;
	uint8_t pid_period;
	uint8_t disable;
	float speed_diff_ratio;
	float speed_diff_ratio_temp;
	_Bool is_reverse_trend;
	PID_STRUCT speed_pid_s;
	
	uint32_t current;
	uint8_t alert;
	uint8_t position_adci;
	uint8_t current_adci;
	
	uint16_t cold_start_up;
	uint16_t brake_duration;
	uint16_t brake_cushioning;
	KalmanFilter kf;
	KalmanFilter kf_duty;
	
	//uint8_t opt_calibration;
	
	uint32_t limit1_adc;
	uint32_t limit2_adc;
	uint8_t adc_set_hall_cnt;

	uint8_t max_angle;
	uint8_t standard_angle;
	uint8_t idle_angle;
	uint8_t magnets;
	uint8_t i2c_get_period;
	uint16_t *magnet_angle;
	uint8_t *i2c_state;

	int32_t run_step_stall;
	int32_t error_step_stall;
	uint8_t set_pos;
	uint8_t set_dir;
	uint8_t set_speed;
	uint8_t cmd_positon_mode;
	uint32_t run_step_hall_index_cnt;
	uint8_t cmd_reverse_rotation;
	uint8_t throttle_control;

	float radian_buf[7];

	uint32_t hall_tick;
	uint32_t hall_tick_prev;
	uint32_t hall_tick_period;

	uint16_t hall_tim_cnt;
	uint16_t hall_tim_cnt_prev;
	uint16_t hall_tim_cnt_period;
	
	int32_t hall_speed_cnt;
	int32_t hall_speed_cnt_prev;
	int32_t hall_speed_cnt_copy;

	FOC_STRUCT focs;
	//uint32_t focs_ctrl_cnt;
	uint32_t focs_period_cnt;
	//uint8_t focs_radian_calc_cnt;
	//uint32_t cnt_100ms;

	uint8_t drv_mode;

} BLDC_STRUCT;

extern BLDC_STRUCT bldc_s_n[MOTOR_NUMBER];
void set_speed_target(BLDC_STRUCT *p_bldc, float speed);
void init_bldc();
void generate_sin_table(void);
float get_speed_cnt(uint8_t motor_index);
void set_step_speed(uint8_t n, float speed, int32_t run_step);
void disable_all_motor();
void set_speed_target(BLDC_STRUCT *p_bldc, float speed);
//extern float sin_table[SIN_TABLE_SIZE];
//extern uint32_t SinusoidalWaveTable[SINE_TABLE_SIZE];
//extern void read_hall_port();

void bldc_handle(uint32_t tick_temp);
#ifdef __cplusplus
}
#endif

#endif


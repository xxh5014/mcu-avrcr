#include "bldc.h"
#include "math.h"
#include "usart.h"
#include "pid_control.h"
#include "adc.h"
#include "embedfire.h"
#include "as5600.h"

#define SINE_TABLE_SIZE			384
#define SIN_TABLE_SIZE 256
void run_sine(uint8_t motor_n);

uint16_t sin_table_1[SIN_TABLE_SIZE];
uint16_t sin_table_2[SIN_TABLE_SIZE];
uint16_t sin_table_3[SIN_TABLE_SIZE];


#define M_PI    3.14159265358979323846  /* pi */
#define PWM_FREQUENCY 20000  // PWM频率：20kHz（可以根据电机需求调整）
uint16_t sin_table[SIN_TABLE_SIZE];
void generate_sin_table(void) {
	int i;
	int i32;
	float f_temp;
	i32 = 0;
    for (int i = 0; i < SIN_TABLE_SIZE; i++) {
        f_temp = (sin(2 * M_PI * i / SIN_TABLE_SIZE) + 1) * 0.5;  // 将正弦波转换为 0 到 1 之间的值
		f_temp *= 500;
		sin_table[i] = round(f_temp);
    }
    //for (int i = 195; i < SIN_TABLE_SIZE; i++) {
    //    f_temp = (sin(2 * M_PI * i / SIN_TABLE_SIZE) + 1) * 0.5;  // 将正弦波转换为 0 到 1 之间的值
	//	f_temp *= 800;
	//	sin_table[i32++] = round(f_temp);
    //}
    //for (int i = 0; i < 195; i++) {
    //    f_temp = (sin(2 * M_PI * i / SIN_TABLE_SIZE) + 1) * 0.5;  // 将正弦波转换为 0 到 1 之间的值
	//	f_temp *= 800;
	//	sin_table[i32++] = round(f_temp);
    //}
	for(i=0; i<SIN_TABLE_SIZE; i++) {
		sin_table_1[i] = 0;
		sin_table_2[i] = 0;
		sin_table_3[i] = 0;
	}
}

// 按照霍尔 001,101,100,110,010,011 对应电角度中心
// 实际角度需要按你的电机校准
const float HallAngleCenter[6] = {
    30.0f,
    90.0f,
    150.0f,
    210.0f,
    270.0f,
    330.0f
};

// 六步对应的 index
uint8_t Hall2Index[8] = {
    0,  //000 (无效)
    1,  //001
    2,  //010
    3,  //011
    4,  //100
    5,  //101
    6,  //110
    0   //111 (无效)
};

volatile float elec_angle = 0;     // 当前电角度(0~360°)
volatile float elec_speed = 0;     // 电角速度(°/s)
volatile float duty_max = 0.7f;    // 最大占空比
volatile float torque_cmd = 0.4f;  // 目标幅度(0~1)

uint8_t hall_now = 0;
uint8_t hall_prev = 0;
uint8_t hall_index = 0;

// 时间戳（us）
uint32_t hall_last_time = 0;
uint32_t hall_now_time  = 0;

// 每段 60° 的电角速度
float section_speed = 0;

// 转换角度到弧度
#define DEG2RAD(x) ((x) * 0.017453292f)
// TIM1->CCR1/CCR2/CCR3 为三相 PWM 输出
void BLDC_SineDrive(uint8_t motor_n,  float angle_deg, float amp)
{
    float rad_A = DEG2RAD(angle_deg);
    float rad_B = DEG2RAD(angle_deg - 120.0f);
    float rad_C = DEG2RAD(angle_deg + 120.0f);

    float Ua = (sinf(rad_A) * amp * duty_max + 1.0f) * 0.5f;
    float Ub = (sinf(rad_B) * amp * duty_max + 1.0f) * 0.5f;
    float Uc = (sinf(rad_C) * amp * duty_max + 1.0f) * 0.5f;

	//cw:acb ccw:cba
#define HALF_FULL_DUTY 1600
	*bldc_s_n[motor_n].w1_duty = (uint16_t)(Uc * HALF_FULL_DUTY);
	HAL_GPIO_WritePin(bldc_s_n[motor_n].gt_w1, bldc_s_n[motor_n].pin_w1, GPIO_PIN_SET);

	*bldc_s_n[motor_n].w2_duty = (uint16_t)(Ub * HALF_FULL_DUTY);
	HAL_GPIO_WritePin(bldc_s_n[motor_n].gt_w2, bldc_s_n[motor_n].pin_w2, GPIO_PIN_SET);

	*bldc_s_n[motor_n].w3_duty = (uint16_t)(Ua * HALF_FULL_DUTY);
	HAL_GPIO_WritePin(bldc_s_n[motor_n].gt_w3, bldc_s_n[motor_n].	pin_w3, GPIO_PIN_SET);
}

//////////////11111111 START////////////////////
#define SINE_TABLE_OFFSET_1		128		/* SINE_TABLE_SIZE */
static uint32_t SinusoidalWaveTable[SINE_TABLE_SIZE] = {
127,131,135,138,142,145,149,152,155,159,162,165,168,171,174,177,180,183,186,189,192,194,197,200,
202,205,207,210, 212,214,217,219,221,223,225,227,229,231,232,234,236,237,239,240,242,243,244,245,
247,248,249,250,250,251,252,253,253,254,254,255,255,255,255,255,255,255,255,255,255,255,254,254,
253,253,252,252,251,250,249,248,247,246,245,244,242,241,240,238,237,235,233,232,230,228,226,224,
222,222,225,226,228,230,232,234,235,237,238,240,241,243,244,245,246,247,248,249,250,251,252,252,
253,254,254,254,255,255,255,255,255,255,255,255,255,255,254,254,254,253,252,252,251,250,249,248,
247,246,245,244,243,241,240,238,237,235,234,232,230,228,227,225,223,220,218,216,214,212,209,207,
204,202,199,197,194,191,188,185,183,180,177,174,171,167,164,161,158,154,151,148,144,141,137,134,
130,127,123,119,116,112,108,104,101, 97, 93, 89, 85, 81, 77, 73, 69, 65, 61, 57, 53, 49, 45, 41,
36, 32, 28, 24, 20, 16, 12, 7, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 6, 10, 15, 19, 23, 27, 31,
35, 39, 44, 48, 52, 56, 60, 64, 68, 72, 76, 80, 84, 88, 92, 96, 99,103,107,111,115,118,121,124
};

/*
void run_sine(uint8_t motor_n) {
	//uint32_t dt = hall_now_time - hall_last_time;  // us
	//hall_last_time = hall_now_time;
	//
	//if (dt > 50)  // 防抖 + 有效
	//{
	//    // 每段 60°，电角速度 = 60° / 时间
	//    section_speed = 60.0f / (dt * 1e-6f);  // °/s
	//    elec_speed = section_speed;
	//
	//    // 设置新段开始角度（段的开始 = 中心 - 30）
	//    elec_angle = HallAngleCenter[hall_index] - 30.0f;
	//    if (elec_angle < 0)
	//        elec_angle += 360.0f;
	//}

	BLDC_SineDrive(motor_n,  bldc_s_n[motor_n].sine_angle, torque_cmd);
	if(bldc_s_n[motor_n].sine_angle<bldc_s_n[motor_n].sine_angle_max) bldc_s_n[motor_n].sine_angle+=20;
}*/
//////////////11111111 END////////////////////
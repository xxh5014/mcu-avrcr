#include "embedfire.h"
#include "usart.h"
#include "pid_control.h"
#include "bldc.h"
#include "math.h"

#define MSG_H2L_P_I_D_ARG 0x10
#define MSG_H2L_TARGET_VALUE 0x11
#define MSG_H2L_START_VALUE 0x12
#define MSG_H2L_STOP_VALUE 0x13
#define MSG_H2L_RESET_VALUE 0x14
#define MSG_H2L_PERIODIC_VALUE 0x15

#define MSG_L2H_TARGET_VALUE 0x01
#define MSG_L2H_ACTUAL_VALUE 0x02
#define MSG_L2H_P_I_D_VALUE 0x03
#define MSG_L2H_START_VALUE 0x04
#define MSG_L2H_STOP_VALUE 0x05
#define MSG_L2H_PERIODIC_VALUE 0x06

float f_p;
float f_i;
float f_d;
uint32_t target_val;
uint8_t pid_chx;

PROTOCAL_STRUCT send_protocol;
uint8_t send_protocol_data[128];

uint8_t chx;
void handle_embedfire(PROTOCAL_STRUCT *protocol) {
	float f_temp;
	uint8_t motor_n;
	uint32_t periodic_val;
	pid_chx = (uint8_t)protocol->data[4];
	switch(pid_chx) {
		case 0x01:{motor_n = 0;} break;
		case 0x02:{motor_n = 1;} break;
		default:{
			motor_n = 0;
		}
	}
	switch(protocol->cmd) {
		case MSG_H2L_P_I_D_ARG: {
			f_p = *(float*)(protocol->data+10);
			f_i = *(float*)(protocol->data+14);
			f_d = *(float*)(protocol->data+18);
			//myprint(SERIAL_N_DEBUG, "chx%d, P:%.3f, I:%.3f, D:%.3f\r\n", chx, f_p, f_i, f_d);
		} break;
		case MSG_H2L_TARGET_VALUE: {
			target_val = *(uint32_t*)(protocol->data+10);
			//bldc_s_n[motor_n].run_step = target_val;
			//bldc_s_n[motor_n].positon_self_lock = 0;
			set_speed_target(&bldc_s_n[motor_n], (float)target_val);
			//embedfire_send_actual_val(0x02, target_val);
			//myprint(SERIAL_N_DEBUG, "TAR:%d\r\n", target_val);
		} break;
		case MSG_H2L_PERIODIC_VALUE: {
			periodic_val = *(int*)(protocol->data+10);
			bldc_s_n[motor_n].speed_pid_s.period = periodic_val;//adj_duration
			set_speed_target(&bldc_s_n[motor_n], (float)periodic_val);
			//bldc_s_n[motor_n].speed_ell = round(f_temp*0.96);
			//bdcm_s.cmd_finish = 0;

			//myprint(SERIAL_N_DEBUG, "PER:%d\r\n", periodic_val);
		} break;
	}
}

void embedfire_send_actual_val(uint8_t ch, uint32_t actual_val) {
	uint8_t u8_array[128];
	uint8_t u8_index;
	send_protocol.data = send_protocol_data;
	u8_index = 0;
	u8_array[u8_index++] = ch;
	u8_array[u8_index++] = MSG_L2H_ACTUAL_VALUE;
	u8_array[u8_index++] = actual_val&0xFF;
	actual_val >>= 8;
	u8_array[u8_index++] = actual_val&0xFF;
	actual_val >>= 8;
	u8_array[u8_index++] = actual_val&0xFF;
	actual_val >>= 8;
	u8_array[u8_index++] = actual_val&0xFF;
	protocal_embedfire_report(u8_array, u8_index, &send_protocol);
	usart_write(SERIAL_N_DEBUG, send_protocol.data, send_protocol.w_index);
}


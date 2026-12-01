#include "embedfire.h"
#include "usart.h"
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


PROTOCAL_STRUCT send_protocol;
uint8_t send_protocol_data[128];


uint8_t chx;
uint8_t handle_embedfire(PROTOCAL_STRUCT *protocol) {
	uint8_t index;
	float f_p;
	float f_i;
	float f_d;
	float f_temp;
	uint32_t target_val;
	uint32_t periodic_val;
	uint8_t pid_chx = (uint8_t)protocol->data[4];
	
	switch(pid_chx) {
		case 0x01:{index = 0;} break;
		case 0x02:{index = 1;} break;
		default:{
			index = 0;
		}
	}
	switch(protocol->cmd) {
		case MSG_H2L_P_I_D_ARG: {
			f_p = *(float*)(protocol->data+10);
			f_i = *(float*)(protocol->data+14);
			f_d = *(float*)(protocol->data+18);
			
			//pid_s[index].Kp = f_p;
			//pid_s[index].Ki = f_i;
			//pid_s[index].Kd = f_d;
		} break;
		case MSG_H2L_TARGET_VALUE: {
			uint32_t target_val;
			target_val = *(uint32_t*)(protocol->data+10);
			//pid_s[index].target_val = target_val;
			//myprint(SERIAL_N_DEBUG, "TAR:%d\r\n", target_val);
		} break;
		case MSG_H2L_PERIODIC_VALUE: {
			uint32_t periodic_val;
			periodic_val = *(int*)(protocol->data+10);
			//pid_s[index].period = periodic_val;//adj_duration
		} break;
	}
	return pid_chx;
}

void embedfire_send_actual_val(uint8_t ch, int32_t actual_val) {
	uint8_t u8_array[128];
	uint8_t u8_index;
	send_protocol.data = send_protocol_data;
	u8_index = 0;
	u8_array[u8_index++] = ch;
	u8_array[u8_index++] = MSG_L2H_ACTUAL_VALUE;
	
	uint8_t *u8p = (uint8_t *)&actual_val;
	u8_array[u8_index++] = u8p[0];
	u8_array[u8_index++] = u8p[1];
	u8_array[u8_index++] = u8p[2];
	u8_array[u8_index++] = u8p[3];
	protocal_embedfire_report(u8_array, u8_index, &send_protocol);
	usart_write(SERIAL_N_DEBUG, send_protocol.data, send_protocol.w_index);
}


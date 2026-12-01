#include "protocol.h"
#include "usart.h"

#include <stdio.h>
#include <stdarg.h>
#include <string.h>

//u8赋值给u16直接赋值给地址，不用做左移右移动作
void protocol_init(PROTOCAL_STRUCT *protocol, uint8_t* data, uint16_t data_size) {
	protocol->data = data;
	protocol->DATA_SIZE = data_size;
	protocol->rx_stage = STAGE_H1;
	protocol->p_msg_len = (uint8_t *)(&protocol->msg_len);
}

uint8_t parsing_2X3X(uint8_t time_out, uint8_t u8_data, PROTOCAL_STRUCT *protocol) { 
	int i;
	uint16_t u16_ret;
	if(!time_out) protocol->rx_stage = STAGE_H1;

	protocol->u8_vcode += u8_data;
	switch(protocol->rx_stage) {
		case STAGE_FINISH:
		case STAGE_H1: {
			switch(u8_data) {
				case 0x20:protocol->total_data_size = 0;case 0x21:protocol->msg_len=0x1F;protocol->package_data_size = 60;break;
				case 0x22:protocol->total_data_size = 0;case 0x23:protocol->msg_len=0x1F;protocol->package_data_size = 90;break;
				case 0x24:protocol->total_data_size = 0;case 0x25:protocol->msg_len=0x1F;protocol->package_data_size = 120;break;

				case 0x30:protocol->total_data_size = 0;case 0x31:protocol->msg_len=0x00;protocol->package_data_size = 60;break;
				case 0x32:protocol->total_data_size = 0;case 0x33:protocol->msg_len=0x00;protocol->package_data_size = 90;break;
				case 0x34:protocol->total_data_size = 0;case 0x35:protocol->msg_len=0x00;protocol->package_data_size = 120;break;
				default: protocol->package_data_size = 0;break;
			}
			if(protocol->package_data_size) {
				protocol->r_index = 0;
				protocol->rx_stage = STAGE_LEN_0;
				protocol->data[protocol->r_index++] = u8_data;
				protocol->u8_vcode = u8_data;
			}
		} break;
		case STAGE_LEN_0: {
			if(u8_data<=protocol->msg_len) {
				protocol->data[protocol->r_index++] = u8_data;
				protocol->p_msg_len[2] = u8_data;
				protocol->rx_stage = STAGE_LEN_1;
			} else 
				protocol->rx_stage = STAGE_H1;
		} break;
		case STAGE_LEN_1: {
			protocol->data[protocol->r_index++] = u8_data;
			protocol->p_msg_len[1] = u8_data;
			protocol->rx_stage = STAGE_LEN_2;
		} break;
		case STAGE_LEN_2: {
			protocol->data[protocol->r_index++] = u8_data;
			protocol->msg_start = protocol->r_index;
			protocol->p_msg_len[0] = u8_data;
			protocol->msg_index = 0;
			protocol->rx_stage = STAGE_MSG;

			if(!protocol->total_data_size) {
				protocol->package_index = 0;
				protocol->total_data_size = protocol->msg_len;
			} else if(protocol->total_data_size>protocol->msg_len)
				protocol->package_index = protocol->total_data_size-protocol->msg_len;

			if(protocol->msg_len>protocol->package_data_size) {
				protocol->msg_len = protocol->package_data_size;
			}
		} break;
		case STAGE_MSG: {
			if(protocol->r_index<protocol->DATA_SIZE) {
				protocol->data[protocol->r_index++] = u8_data;
				protocol->msg_index++;
				if(protocol->msg_index == protocol->msg_len) {
					protocol->rx_stage = STAGE_VERIF_L;
				}
			} else {
				protocol->rx_stage = STAGE_H1;
			}
		} break;
		case STAGE_VERIF_L: {
			protocol->data[protocol->r_index++] = u8_data;
			if(!protocol->u8_vcode) {
				protocol->rx_stage = STAGE_FINISH;
				return STAGE_FINISH;
			} else if(!u8_data) {
				if(protocol->u8_type==0xFF) {
					protocol->rx_stage = STAGE_FINISH;
					return STAGE_FINISH;
				}
			}
			protocol->rx_stage = STAGE_H1;
		} break;
		default :{
			protocol->rx_stage = STAGE_H1;
		}
	}
	return protocol->rx_stage;
}

uint8_t packing_2X3X_cs(uint8_t pack_type, uint8_t *p_cs, uint32_t data_len, uint8_t* msg_out) {
	uint8_t *p_length = (uint8_t *)&data_len;
	uint8_t cs;
	
	msg_out[0] = pack_type;
	cs = pack_type;
	msg_out[1] = p_length[2];
	cs += msg_out[1];
	msg_out[2] = p_length[1];
	cs += msg_out[2];
	msg_out[3] = p_length[0];
	cs += msg_out[3];
	
	int index = HEADER_2X3X_SIZE;
	if(p_cs != NULL) {
		cs += *p_cs;
		index += data_len;
	} else {
		for(int i=0; i<data_len; i++) {
			cs += msg_out[index++];
		}
	}
	msg_out[index++] = 0-cs;

	return index;
}










#define HEAD_EF_1	0x53
#define HEAD_EF_2	0x5A
#define HEAD_EF_3	0x48
#define HEAD_EF_4	0x59
uint8_t parsing_embedfire(uint8_t time_out, uint8_t u8_data, PROTOCAL_STRUCT *protocol) {
	uint16_t u16_ret;
	uint32_t u32_temp;
	uint8_t u8_vcode;
	int i;
	if(!time_out)
		protocol->rx_stage = STAGE_H1;
	switch(protocol->rx_stage) {
		case STAGE_FINISH: {
			if(u8_data==HEAD_EF_1) protocol->rx_stage = STAGE_H2;
		} break;
		case STAGE_H1: {
			if(u8_data==HEAD_EF_1) protocol->rx_stage = STAGE_H2;
		} break;
		case STAGE_H2: {
			 
			protocol->w_index = 0;
			protocol->data[protocol->w_index++] = HEAD_EF_1;
			if(u8_data==HEAD_EF_2) {
				protocol->rx_stage = STAGE_H3;
				protocol->data[protocol->w_index++] = u8_data;
			} else protocol->rx_stage = STAGE_H1;
		} break;
		case STAGE_H3: {
			if(u8_data==HEAD_EF_3) {
				protocol->rx_stage = STAGE_H4;
				protocol->data[protocol->w_index++] = u8_data;
			} else protocol->rx_stage = STAGE_H1;
		} break;
		case STAGE_H4: {
			if(u8_data==HEAD_EF_4) {
				protocol->rx_stage = STAGE_TYPE;
				protocol->data[protocol->w_index++] = u8_data;
			} else protocol->rx_stage = STAGE_H1;
		} break;
		case STAGE_TYPE: {
			protocol->data[protocol->w_index++] = u8_data;
			protocol->u8_type = u8_data;
			protocol->rx_stage = STAGE_LEN_0;
		} break;
		case STAGE_LEN_0: {
			protocol->data[protocol->w_index++] = u8_data;
			protocol->msg_len = u8_data;
			protocol->rx_stage = STAGE_LEN_1;
		} break;
		case STAGE_LEN_1: {
			protocol->data[protocol->w_index++] = u8_data;
			u32_temp = u8_data;
			u32_temp <<= 8;
			u32_temp &= 0xFF00;
			protocol->msg_len += u32_temp;
			protocol->rx_stage = STAGE_LEN_2;
		} break;
		case STAGE_LEN_2: {
			protocol->data[protocol->w_index++] = u8_data;
			u32_temp = u8_data;
			u32_temp <<= 16;
			u32_temp &= 0xFF0000;
			protocol->msg_len += u32_temp;
			protocol->rx_stage = STAGE_LEN_3;
		} break;
		case STAGE_LEN_3: {
			protocol->data[protocol->w_index++] = u8_data;
			u32_temp = u8_data;
			u32_temp <<= 24;
			u32_temp &= 0xFF000000;
			protocol->msg_len += u32_temp;
			protocol->rx_stage = STAGE_TYPE2;
		} break;
		case STAGE_TYPE2: {
			protocol->data[protocol->w_index++] = u8_data;
			protocol->cmd = u8_data;
			protocol->rx_stage = STAGE_MSG;
		} break;
		case STAGE_MSG: {
			protocol->data[protocol->w_index++] = u8_data;
			if(protocol->w_index==protocol->msg_len) {
					//protocol->rx_stage = STAGE_FINISH;
					
				//
//HAL_UART_Transmit(&huart3, (uint8_t*)&u8_data, 1, 0xFFF);
				u32_temp = protocol->msg_len-1;
				u8_vcode = 0;
				for(i=0; i<u32_temp; i++) {
					u8_vcode += protocol->data[i];
				}
				if(u8_vcode==u8_data) {
					protocol->rx_stage = STAGE_FINISH;
					HAL_UART_Transmit(&huart5, (uint8_t*)&(protocol->data[0]), 1, 0xFFF);
				}
				//HAL_UART_Transmit(&huart3, (uint8_t*)&u8_vcode, 1, 0xFFF);
				//HAL_UART_Transmit(&huart3, (uint8_t*)&u8_data, 1, 0xFFF);
			}
		} break;
	}
	return protocol->rx_stage;
}
void protocal_embedfire_report(uint8_t *u8_array, uint8_t array_cnt, PROTOCAL_STRUCT *protocol) {
	uint32_t u32_temp;
	int i;
	protocol->w_index = 0;
	protocol->data[protocol->w_index++] = 0x53;
	protocol->data[protocol->w_index++] = 0x5A;
	protocol->data[protocol->w_index++] = 0x48;
	protocol->data[protocol->w_index++] = 0x59;
	protocol->data[protocol->w_index++] = u8_array[0];
	protocol->data[protocol->w_index++] = 0x00;
	protocol->data[protocol->w_index++] = 0x00;
	protocol->data[protocol->w_index++] = 0x00;
	protocol->data[protocol->w_index++] = 0x00;
	for(i=1; i<array_cnt; i++) {
		protocol->data[protocol->w_index++] = u8_array[i];
	}
	u32_temp = protocol->w_index+1;
	uint8_t *u8p = (uint8_t *)&u32_temp;
	protocol->data[5] = u8p[0];
	protocol->data[6] = u8p[1];
	protocol->data[7] = u8p[2];
	protocol->data[8] = u8p[3];
	protocol->u8_vcode = 0;
	for(i=0; i<protocol->w_index; i++) {
		protocol->u8_vcode += protocol->data[i];
	}
	protocol->data[protocol->w_index++] = protocol->u8_vcode;
}



#ifndef __PROTOCOL_H__
#define __PROTOCOL_H__

#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

#define PROTOCAL_A_REPORT_HEAD_1 0xAF;
#define PROTOCAL_A_REPORT_HEAD_2 0x05;
#define PROTOCAL_A_CMD_LEN 0x01;


#define PROTOCAL_A_MSG_START 0x03

#define HEADER_2X3X_SIZE	4

typedef enum {
	STAGE_FINISH = 0,

	STAGE_H1,
	STAGE_H2,
	STAGE_H3,
	STAGE_H4,
	STAGE_TYPE,
	STAGE_TYPE1,
	STAGE_TYPE2,
	STAGE_LEN_0,
	STAGE_LEN_1,
	STAGE_LEN_2,
	STAGE_LEN_3,
	STAGE_MSG,
	STAGE_MSG1,
	STAGE_MSG2,
	STAGE_MSG3,
	STAGE_DATA1,
	STAGE_DATA2,
	STAGE_DATA3,
	STAGE_DATA4,
	STAGE_CMD1,
	STAGE_CMD2,
	STAGE_VERIF_H,
	STAGE_VERIF_L,
	STAGE_END_1,
	STAGE_END_2,
} STAGE_ENUM;


extern unsigned short Cal_CRC16(unsigned char *data, unsigned int size);
typedef struct {
	uint8_t w_index;
	uint16_t msg_index;
	uint32_t r_index;
	uint32_t count;
	uint32_t msg_len;
	uint8_t *p_msg_len;
	uint8_t rx_stage;
	uint8_t u8_type;
	uint16_t u16_type;
	uint16_t cmd;
	uint16_t u16_vcode;
	uint8_t u8_vcode;
	uint8_t msg_start;
	uint8_t *data;
	uint32_t DATA_SIZE;
	int32_t package_index;
	int32_t package_data_size;
	int32_t total_data_size;
	uint16_t fsm_index;
} PROTOCAL_STRUCT;

extern void protocol_init(PROTOCAL_STRUCT *protocol, uint8_t* data, uint16_t data_size);
uint8_t parsing_2X3X(uint8_t time_out, uint8_t u8_data, PROTOCAL_STRUCT *protocol);
uint8_t packing_2X3X_cs(uint8_t pack_type, uint8_t *p_cs, uint32_t length, uint8_t* msg_out);
uint8_t parsing_embedfire(uint8_t time_out, uint8_t u8_data, PROTOCAL_STRUCT *protocol);
void protocal_embedfire_report(uint8_t *u8_array, uint8_t array_cnt, PROTOCAL_STRUCT *protocol);

#ifdef __cplusplus
}
#endif

#endif


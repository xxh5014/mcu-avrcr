#include "as5600.h"
#include "usart.h"
#include "i2c.h"
#include "math.h"



#define AS5600_I2C_ADDRESS 0x36 << 1  // AS5600 I2C??
#define AS5600_STATUS                 0x0B       // ?????
#define RAW_ANGLE_REG_HI    0x0C        // ????????
#define RAW_ANGLE_REG_LO    0x0D        // ????????

typedef enum {
    HANDLE_NONE = 0,
    DETECT_MAGNET,
    READ_ANGLE,
} ENUM_AS5600_StatusHandle;
uint8_t i2c1_state_handle;
uint8_t i2c2_state_handle;

volatile uint8_t i2c1_rx_buffer[2];
volatile uint8_t i2c1_tx_buffer[1];
volatile uint8_t i2c2_rx_buffer[2];
volatile uint8_t i2c2_tx_buffer[1];
volatile uint16_t magnets1 = 0;  
volatile uint16_t magnets2 = 0;  
uint16_t raw1_angle = 0;  
uint16_t raw2_angle = 0;  
uint8_t i2c1_state = 0;   
uint8_t i2c2_state = 0;   

uint8_t magnets1_status;
uint8_t magnets2_status;


void init_as5600_IT2() {
	i2c1_state_handle = READ_ANGLE;
	i2c2_state_handle = READ_ANGLE;
	i2c1_state = I2C_ERROR;
	i2c2_state = I2C_ERROR;
	__HAL_I2C_ENABLE_IT(&hi2c1, I2C_IT_EVT | I2C_IT_ERR);
	__HAL_I2C_ENABLE_IT(&hi2c2, I2C_IT_EVT | I2C_IT_ERR);
}
uint8_t AS5600_DetectMagnets() {
	uint8_t status;
	uint8_t reg = AS5600_STATUS;

	if (i2c1_state == I2C_IDLE) {
		i2c1_tx_buffer[0] = AS5600_STATUS;
		i2c1_state = I2C_WRITE_START;
		HAL_I2C_Master_Transmit_IT(&hi2c1, AS5600_I2C_ADDRESS, (uint8_t*)i2c1_tx_buffer, 1);
	}
	if (i2c2_state == I2C_IDLE) {
		i2c2_tx_buffer[0] = AS5600_STATUS;
		i2c2_state = I2C_WRITE_START;
		HAL_I2C_Master_Transmit_IT(&hi2c2, AS5600_I2C_ADDRESS, (uint8_t*)i2c2_tx_buffer, 1);
	}
	return -1;
}
void restart_get(uint8_t id, uint8_t reset_i2c) {
	if(id) {
		if(reset_i2c) devIICReset(&hi2c2);
		i2c2_state = I2C_IDLE;
	} else {
		if(reset_i2c) devIICReset(&hi2c1);
		i2c1_state = I2C_IDLE;
	}
}
int8_t AS5600_Get_Angle(uint8_t id) {
	if(id) {
		if (i2c2_state == I2C_IDLE) {
			i2c2_tx_buffer[0] = RAW_ANGLE_REG_HI;
			i2c2_state = I2C_WRITE_START;
			HAL_I2C_Master_Transmit_IT(&hi2c2, AS5600_I2C_ADDRESS, (uint8_t*)i2c2_tx_buffer, 1);
		} else if (i2c2_state == I2C_READ_COMPLETE) {
			i2c2_state = I2C_IDLE;
			//float angle_deg = (raw2_angle * 360.0f) / 4096.0f;
			//raw2_angle = round(angle_deg);
			return 1;
		} else if(i2c2_state == I2C_ERROR) {
			return -1;
		}
	} else {
		if (i2c1_state == I2C_IDLE) {
			i2c1_tx_buffer[0] = RAW_ANGLE_REG_HI;
			i2c1_state = I2C_WRITE_START;
			HAL_I2C_Master_Transmit_IT(&hi2c1, AS5600_I2C_ADDRESS, (uint8_t*)i2c1_tx_buffer, 1);
		} else if (i2c1_state == I2C_READ_COMPLETE) {
			i2c1_state = I2C_IDLE;
			//float angle_deg = (raw1_angle * 360.0f) / 4096.0f;
			//raw1_angle = round(angle_deg);
			return 1;
		} else if(i2c1_state == I2C_ERROR) {
			return -1;
		}
	}
	return 0;
}
uint8_t AS5600_Get_Status(void) {
    if (i2c1_state == I2C_READ_COMPLETE) {
			i2c1_state = I2C_IDLE;
			magnets1 = magnets1_status;
        //return magnets1_status;
			//myprint(SERIAL_N_DEBUG, "magnets1_status:%x ", magnets1_status);
    }
    if (i2c2_state == I2C_READ_COMPLETE) {
			i2c2_state = I2C_IDLE;
			magnets2 = magnets1_status;
			//myprint(SERIAL_N_DEBUG, "magnets2_status:%x\r\n", magnets2_status);
        //return magnets1_status;
    }
    return 0xFF; // ¡ä¨ª?¨®?¦Ì
}

void I2C1_MasterTxCpltCallback() {
	switch(i2c1_state_handle) {
		case HANDLE_NONE: {
			
		} break;
		case DETECT_MAGNET: {
			HAL_I2C_Master_Receive_IT(&hi2c1, AS5600_I2C_ADDRESS | 0x01, (uint8_t*)i2c1_rx_buffer, 1);
			i2c1_state = I2C_READ_START;
		} break;
		case READ_ANGLE: {
			HAL_I2C_Master_Receive_IT(&hi2c1, AS5600_I2C_ADDRESS | 0x01, (uint8_t*)i2c1_rx_buffer, 2);
			i2c1_state = I2C_READ_START;
			
		} break;
	}
}
void I2C1_MasterRxCpltCallback() {
	switch(i2c1_state_handle) {
		case HANDLE_NONE: {
			
		} break;
		case DETECT_MAGNET: {
			magnets1_status = i2c1_rx_buffer[0];
		} break;
		case READ_ANGLE: {
			raw1_angle = (i2c1_rx_buffer[0] << 8) | i2c1_rx_buffer[1];
		} break;
	}
	i2c1_state = I2C_READ_COMPLETE;
}
void I2C1_ErrorCallback() {
	i2c1_state = I2C_ERROR;
}
void I2C2_MasterTxCpltCallback() {
	switch(i2c2_state_handle) {
		case HANDLE_NONE: {
			
		} break;
		case DETECT_MAGNET: {
			HAL_I2C_Master_Receive_IT(&hi2c2, AS5600_I2C_ADDRESS | 0x01, (uint8_t*)i2c2_rx_buffer, 1);
			i2c2_state = I2C_READ_START;
		} break;
		case READ_ANGLE: {
					
			if (i2c2_state == I2C_WRITE_START) {
				HAL_I2C_Master_Receive_IT(&hi2c2, AS5600_I2C_ADDRESS | 0x01, (uint8_t*)i2c2_rx_buffer, 2);
				i2c2_state = I2C_READ_START;
			}
		} break;
	}
}
void I2C2_MasterRxCpltCallback() {
	switch(i2c2_state_handle) {
		case HANDLE_NONE: {
			
		} break;
		case DETECT_MAGNET: {
			magnets2_status = i2c2_rx_buffer[0];
		} break;
		case READ_ANGLE: {
			raw2_angle = (i2c2_rx_buffer[0] << 8) | i2c2_rx_buffer[1];
		} break;
	}
	i2c2_state = I2C_READ_COMPLETE;
}
void I2C2_ErrorCallback() {
	i2c2_state = I2C_ERROR;
}
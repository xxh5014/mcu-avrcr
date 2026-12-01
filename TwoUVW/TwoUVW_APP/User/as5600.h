#ifndef __AS5600_H
#define __AS5600_H

#include "stm32f1xx_hal.h"  //这个需要根据不同的芯片类型进行变换
#include "main.h"

#define I2C_IDLE         0
#define I2C_WRITE_START  1
#define I2C_READ_START   2
#define I2C_READ_COMPLETE 3
#define I2C_ERROR        4

void init_as5600_IT2();
uint8_t AS5600_DetectMagnets();
uint8_t AS5600_Get_Status(void);
int8_t AS5600_Get_Angle(uint8_t id);
void restart_get(uint8_t id, uint8_t reset_i2c);
extern uint8_t i2c1_state;   
extern uint8_t i2c2_state;   
extern uint16_t raw1_angle;  
extern uint16_t raw2_angle;    

#endif

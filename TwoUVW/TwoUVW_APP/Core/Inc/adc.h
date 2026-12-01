/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    adc.h
  * @brief   This file contains all the function prototypes for
  *          the adc.c file
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __ADC_H__
#define __ADC_H__

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

extern ADC_HandleTypeDef hadc1;

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

void MX_ADC1_Init(void);

/* USER CODE BEGIN Prototypes */
#define M2_CURRENT_ADCI 0
#define M1_CURRENT_ADCI 1
#define M1_POSITION_ADCI 2
#define M2_POSITION_ADCI 3

#define AVRG_MAX_CNT 50
#define CURRENT_1 20
#define ADC_BUFFER_SIZE  4
//extern uint32_t adc0_avrg_buf[AVRG_MAX_CNT];
//extern uint32_t adc1_avrg_buf[AVRG_MAX_CNT];
//extern uint32_t adc_buf[ADC_BUFFER_SIZE]; 
extern uint8_t adc_conv_cplt_callback;
extern void init_adc();
extern uint32_t get_adc_avrg(uint8_t index);
/* USER CODE END Prototypes */

#ifdef __cplusplus
}
#endif

#endif /* __ADC_H__ */


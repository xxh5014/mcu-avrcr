/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    i2s.h
  * @brief   This file contains all the function prototypes for
  *          the i2s.c file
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
#ifndef __I2S_H__
#define __I2S_H__

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* USER CODE BEGIN Includes */
#include "voice.h"
/* USER CODE END Includes */

extern I2S_HandleTypeDef hi2s2;

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

void MX_I2S2_Init(void);

/* USER CODE BEGIN Prototypes */

extern volatile uint32_t i2s1_it_cnt, i2s1_it_half_cnt;
extern volatile uint32_t i2s2_it_cnt, i2s2_it_half_cnt;

#define I2S_QUEUE_CNT     3
typedef struct I2S_QUEUE_STRUCT {
    int16_t buf[I2S_QUEUE_CNT][STEREO_HALF_FRAME_SIZE]; // 音频样本数据
    uint8_t read_index; // 读取索引
    uint8_t write_index; // 写入索引
    I2S_HandleTypeDef *hi2s; // I2S句柄
} I2S_QUEUE_STRUCT;
extern volatile I2S_QUEUE_STRUCT i2s1_stereo_queue;
//指针传递，最好用volatile修饰，否则会导致编译器优化，导致指针失效
void init_i2s();
void push_i2s_stereo(volatile I2S_QUEUE_STRUCT *queue, volatile int16_t *rx_buffer);//指针传递，最好用volatile修饰，否则会导致编译器优化，导致指针失效
void pop_i2s_stereo(volatile I2S_QUEUE_STRUCT *queue);//指针传递，最好用volatile修饰，否则会导致编译器优化，导致指针失效
/* USER CODE END Prototypes */

#ifdef __cplusplus
}
#endif

#endif /* __I2S_H__ */


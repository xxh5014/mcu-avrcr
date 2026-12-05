/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    sai.h
  * @brief   This file contains all the function prototypes for
  *          the sai.c file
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
#ifndef __SAI_H__
#define __SAI_H__

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* USER CODE BEGIN Includes */
#include "voice.h"
/* USER CODE END Includes */

extern SAI_HandleTypeDef hsai_BlockA1;

extern SAI_HandleTypeDef hsai_BlockB1;

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

void MX_SAI1_Init(void);

/* USER CODE BEGIN Prototypes */

//#define MONO_BUFFER_HALF_SIZE       800 //8820  mono
//#define MONO_BUFFER_SIZE       1600 //8820  mono
//#define SAI_RX_LEN 3200
//
//
//#define STEREO_BUFFER_HALF_SIZE       1600 //8820  stereo
//#define STEREO_BUFFER_SIZE       3200 //8820  stereo

#define SAI_QUEUE_CNT     3
typedef struct SAI_QUEUE_STRUCT {
    int32_t samples[SAI_QUEUE_CNT][STEREO_HALF_FRAME_SIZE]; // 音频样本数据
    uint8_t read_index; // 读取索引
    uint8_t write_index; // 写入索引
} SAI_QUEUE_STRUCT;


extern volatile SAI_QUEUE_STRUCT sai1A_audio_queue;
extern volatile SAI_QUEUE_STRUCT sai1B_audio_queue;

void init_sai();
int16_t i24_to_i16(int32_t raw_sample);
int handle_sai(volatile SAI_QUEUE_STRUCT *sai_queue, volatile int16_t *i16_buf);

/* USER CODE END Prototypes */

#ifdef __cplusplus
}
#endif

#endif /* __SAI_H__ */

